#include "carplay.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/manual.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/lang.h"
#include "src/system/core/config.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/net/carplay.h"
#include "src/system/net/wifi.h"
#include "src/system/net/wifitransfer.h"
#include "src/gui/wireless/wifitransfer.h"
#include <string.h>
#ifndef HOST_BUILD
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

lv_obj_t *carplay_screen;
#ifndef HOST_BUILD
static lv_obj_t *car_toggle, *car_box, *car_qr, *car_url, *car_own, *car_note;
static lv_obj_t *body, *step, *change_qr, *advanced, *expand, *intro, *reveal;
static char car_ip[16];

// "Wi-Fi do Sonix": the V1's own WPA2 network. sonix-ap.sh stops the station,
// runs hostapd on wlan0 at 192.168.77.1 and a DHCP server that hands out no
// gateway and no DNS, so the phone keeps mobile data for everything else.
// While the server runs, carplay_running() keeps power.c from parking Wi-Fi
// (parking and the later WIFI:ON is what used to tear the network down).
// Script runs happen on a worker thread; the UI only polls an atomic.
#define AP_SCRIPT "/usr/bin/sonix-ap.sh"
#define AP_IP "192.168.77.1"
enum { AP_IDLE, AP_BUSY, AP_UP, AP_FAILED };
static atomic_int ap_state = AP_IDLE;
static pthread_mutex_t ap_lock = PTHREAD_MUTEX_INITIALIZER;
static bool ap_wifi_was_on;
static lv_timer_t *ap_timer;
static char ap_join[128], ap_ssid[33], ap_psk[64], car_page_url[96], ap_error[32];
static bool qr_shows_page;

static bool own_wifi(void) { return config_get_int("carplay", "own_wifi", 1) != 0; }

// Runs the script; keeps its first two lines of output.
static bool ap_script(const char *arg, char *first, size_t first_size, char *second, size_t second_size) {
	int fds[2];
	if (first && first_size) first[0] = 0;
	if (second && second_size) second[0] = 0;
	if (pipe(fds)) return false;
	pid_t pid = fork();
	if (pid < 0) {
		close(fds[0]);
		close(fds[1]);
		return false;
	}
	if (pid == 0) {
		setsid();
		dup2(fds[1], 1);
		int null = open("/dev/null", O_RDWR);
		if (null >= 0) {
			dup2(null, 0);
			dup2(null, 2);
		}
		for (int fd = 3; fd < 256; fd++) close(fd);
		execl("/bin/sh", "sh", AP_SCRIPT, arg, (char *)NULL);
		_exit(127);
	}
	close(fds[1]);
	FILE *f = fdopen(fds[0], "r");
	char line[96];
	int n = 0;
	while (f && fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (n == 0 && first) snprintf(first, first_size, "%.*s", (int)first_size - 1, line);
		if (n == 1 && second) snprintf(second, second_size, "%.*s", (int)second_size - 1, line);
		n++;
	}
	if (f) fclose(f);
	else close(fds[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void *ap_up_worker(void *unused) {
	(void)unused;
	pthread_mutex_lock(&ap_lock);
	if (!wifi_get_enabled()) wifi_set_enabled_transient(true);
	for (int i = 0; i < 40 && (wifi_busy() || !wifi_available()); i++) usleep(500000);
	char out[32];
	bool ok = ap_script("start", out, sizeof out, NULL, 0) && !strcmp(out, "AP_READY");
	snprintf(ap_error, sizeof ap_error, "%s", out);
	if (ok) ok = ap_script("info", ap_ssid, sizeof ap_ssid, ap_psk, sizeof ap_psk) && *ap_ssid && *ap_psk;
	fprintf(stderr, "carplay: Sonix Wi-Fi %s (%s)\n", ok ? "up" : "did not start", out);
	if (!ok) ap_script("stop", NULL, 0, NULL, 0);
	atomic_store(&ap_state, ok ? AP_UP : AP_FAILED);
	pthread_mutex_unlock(&ap_lock);
	return NULL;
}

static void *ap_down_worker(void *unused) {
	(void)unused;
	pthread_mutex_lock(&ap_lock);
	ap_script("stop", NULL, 0, NULL, 0);
	// Give the radio back through the normal path (sys_server WIFI:OFF/ON),
	// the same as switching Wi-Fi off and on in Settings.
	wifi_set_enabled_transient(false);
	for (int i = 0; i < 40 && wifi_busy(); i++) usleep(250000);
	if (ap_wifi_was_on) wifi_set_enabled_transient(true);
	fprintf(stderr, "carplay: Sonix Wi-Fi off, station restored=%d\n", ap_wifi_was_on);
	atomic_store(&ap_state, AP_IDLE);
	pthread_mutex_unlock(&ap_lock);
	return NULL;
}

static void ap_run(void *(*fn)(void *)) {
	pthread_t t;
	if (pthread_create(&t, NULL, fn, NULL) == 0) pthread_detach(t);
	else fn(NULL);
}

static lv_obj_t *caption(lv_obj_t *parent, const char *key) {
	lv_obj_t *label = lv_label_create(parent);
	lv_obj_set_width(label, lv_pct(100));
	lv_obj_add_style(label, &theme_style_text, 0);
	lv_obj_set_style_text_font(label, &font_ui_14, 0);
	lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
	lv_label_set_text(label, key ? tr(key) : "");
	return label;
}

static void focus_row(lv_obj_t *row) {
	if (lv_screen_active() != carplay_screen) return;
	lv_obj_update_layout(body);
	lv_obj_scroll_to_y(body, lv_obj_get_y(row), LV_ANIM_OFF);
}

static void action_text(lv_obj_t *row, const char *key) {
	lv_label_set_text(lv_obj_get_child(row, 0), tr(key));
}

static void hide_details(void) {
	lv_obj_set_hidden(car_url, true);
	lv_label_set_text(car_url, "");
	action_text(reveal, "carplay_details");
}

static void details_clicked(lv_event_t *event) {
	(void)event;
	if (!*car_ip || !lv_obj_is_hidden(car_url)) {
		hide_details();
		return;
	}
	// The short manual address uses PIN pairing. Never print the QR token.
	char wifi[192] = "";
	if (*ap_join) snprintf(wifi, sizeof wifi, "Wi-Fi  %s\n%s  %s\n\n", ap_ssid, tr("password"), ap_psk);
	char radio[192] = "";
#ifdef SONIX_SHINE
	if (*carplay_radio_password())
		snprintf(radio, sizeof radio, "\n\nAmperfy / Subsonic\nhttp://%s:4398\n%s  sonix\n%s  %s",
		         car_ip, tr("carplay_user"), tr("password"), carplay_radio_password());
#endif
	lv_label_set_text_fmt(car_url, "%shttp://%s:4398/app/\nPIN  %s%s", wifi, car_ip, carplay_pin(), radio);
	lv_obj_set_hidden(car_url, false);
	action_text(reveal, "carplay_hide");
	lv_obj_update_layout(body);
	lv_obj_scroll_to_view(car_url, LV_ANIM_OFF);
}

static void collapse(void) {
	hide_details();
	lv_obj_set_hidden(advanced, true);
	action_text(expand, "carplay_advanced");
}

static void advanced_clicked(lv_event_t *event) {
	(void)event;
	if (!lv_obj_is_hidden(advanced)) {
		collapse();
		focus_row(*car_ip ? step : car_toggle);
		return;
	}
	lv_obj_set_hidden(advanced, false);
	action_text(expand, "carplay_close");
	focus_row(expand);
}

static void show_qr(void) {
	bool page = qr_shows_page || !*ap_join;
	const char *text = page ? car_page_url : ap_join;
	bool ok = *text && lv_qrcode_update(car_qr, text, strlen(text)) == LV_RESULT_OK;
	lv_obj_set_hidden(car_box, !ok);
	lv_obj_set_hidden(step, false);
	lv_label_set_text(step, tr(!ok ? "carplay_manual" : !page ? "carplay_join" :
	                           *ap_join ? "carplay_open" : "carplay_same"));
	lv_obj_set_hidden(change_qr, !*ap_join);
	action_text(change_qr, page ? "carplay_prev" : "carplay_next");
	focus_row(step);
}

static void qr_clicked(lv_event_t *event) {
	(void)event;
	if (!*ap_join) return;
	qr_shows_page = !qr_shows_page;
	show_qr();
}

static void car_off(void) {
	bool ap_active = ap_timer || *ap_join;
	if (ap_timer) {
		lv_timer_delete(ap_timer);
		ap_timer = NULL;
	}
	carplay_stop();
	bluetooth_carplay_hold(false);
	if (ap_active) {
		ap_join[0] = 0;
		atomic_store(&ap_state, AP_BUSY);
		ap_run(ap_down_worker);
	}
	car_ip[0] = 0;
	car_page_url[0] = 0;
	qr_shows_page = false;
	lv_obj_remove_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_set_hidden(car_box, true);
	lv_obj_set_hidden(step, true);
	lv_obj_set_hidden(change_qr, true);
	lv_obj_set_hidden(reveal, true);
	lv_obj_set_hidden(intro, false);
	hide_details();
}

bool carplay_page_release(void) {
	bool was_on = carplay_running() || ap_timer || *ap_join || atomic_load(&ap_state) != AP_IDLE;
	if (was_on) car_off();
	return was_on;
}

bool carplay_page_settling(void) { return atomic_load(&ap_state) == AP_BUSY; }

static void forget_receiver(lv_event_t *event) {
	(void)event;
	car_off();
	if (!carplay_forget()) gui_notify_popup("carplay_reconnect");
}

static void serve_on(const char *ip) {
	char url[96];
	snprintf(car_ip, sizeof car_ip, "%s", ip);
	if (!carplay_start(car_ip, url, sizeof(url))) {
		car_off();
		gui_notify_popup("enable_wi_fi_first");
		return;
	}
	snprintf(car_page_url, sizeof car_page_url, "%s", url);
	bluetooth_carplay_hold(true);
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	collapse();
	lv_obj_set_hidden(intro, true);
	lv_obj_set_hidden(reveal, false);
	show_qr();
}

static void ap_poll(lv_timer_t *timer) {
	(void)timer;
	int s = atomic_load(&ap_state);
	if (s == AP_BUSY) return;
	lv_timer_delete(ap_timer);
	ap_timer = NULL;
	if (s != AP_UP) {
		car_off();
		atomic_store(&ap_state, AP_BUSY);
		ap_run(ap_down_worker);
		gui_notify_popup("carplay_ap_failed");
		return;
	}
	// The iPhone camera joins this network directly; a tap on the QR shows
	// the page address instead.
	snprintf(ap_join, sizeof ap_join, "WIFI:T:WPA;S:%s;P:%s;;", ap_ssid, ap_psk);
	serve_on(AP_IP);
}

static void car_changed(lv_event_t *event) {
	(void)event;
	if (!lv_obj_has_state(car_toggle, LV_STATE_CHECKED)) {
		car_off();
		return;
	}
	if (wifitransfer_running()) {
		// Never cut a file in flight. An idle session is closed the way its own
		// switch closes it, and the user is told why before CarPlay starts.
		if (wifitransfer_busy()) {
			car_off();
			gui_notify_popup("carplay_transfer_busy");
			return;
		}
		wifitransfer_page_stop();
		gui_notify_popup("carplay_transfer_closed");
	}
	if (own_wifi()) {
		if (ap_timer) return;
		if (atomic_load(&ap_state) != AP_IDLE) {
			lv_obj_remove_state(car_toggle, LV_STATE_CHECKED);
			gui_notify_popup("carplay_ap_starting");
			return;
		}
		ap_wifi_was_on = wifi_get_enabled();
		atomic_store(&ap_state, AP_BUSY);
		collapse();
		lv_obj_set_hidden(intro, true);
		lv_label_set_text(step, tr("carplay_ap_starting"));
		lv_obj_set_hidden(step, false);
		ap_run(ap_up_worker);
		ap_timer = lv_timer_create(ap_poll, 500, NULL);
		return;
	}
	char ip[16];
	if (!wifi_interface_address(ip, sizeof(ip))) {
		car_off();
		gui_notify_popup("enable_wi_fi_first");
		return;
	}
	serve_on(ip);
}

static void own_changed(lv_event_t *event) {
	(void)event;
	bool on = lv_obj_has_state(car_own, LV_STATE_CHECKED);
	if (lv_obj_has_state(car_toggle, LV_STATE_CHECKED) || ap_timer) car_off();
	config_set_int("carplay", "own_wifi", on ? 1 : 0);
	config_save();
	lv_label_set_text(car_note, tr(on ? "carplay_ap_help" : "carplay_help"));
}

#ifdef SONIX_SHINE
static lv_obj_t *car_hq;
// Amperfy MP3 quality. Applies to the next radio connection.
static void hq_changed(lv_event_t *event) {
	(void)event;
	bool on = lv_obj_has_state(car_hq, LV_STATE_CHECKED);
	config_set_int("carplay", "mp3_320", on ? 1 : 0);
	config_save();
	carplay_set_radio_kbps(on ? 320 : 192);
}
#endif

static void leaving(lv_event_t *event) {
	(void)event;
	collapse();
}

static void car_loaded(lv_event_t *event) {
	(void)event;
	char ip[16];
	if (*car_ip && !*ap_join && (!wifi_interface_address(ip, sizeof(ip)) || strcmp(ip, car_ip))) {
		car_off();
		gui_notify_popup("carplay_reconnect");
	}
}
#endif

#ifdef HOST_BUILD
bool carplay_page_release(void) { return false; }
bool carplay_page_settling(void) { return false; }
#endif

void carplay_page_init(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(carplay_screen, cfg, "carplay_title");
	manual_attach_help(carplay_screen, settingsrow_page_title(carplay_screen), cfg, "phone", 0, 0);
	lv_obj_set_style_pad_row(container, 2, 0);
#ifdef HOST_BUILD
	lv_obj_t *note = lv_label_create(container);
	lv_label_set_text(note, tr("wifitransfer_unavailable"));
	lv_obj_set_width(note, lv_pct(100));
	lv_obj_add_style(note, &theme_style_text, 0);
	lv_obj_set_style_text_font(note, &font_ui_14, 0);
	lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_CENTER, 0);
#else
	body = container;
	lv_obj_set_style_pad_top(body, 2, 0);
	settingsrow_toggle(container, "carplay_lab", &car_toggle, car_changed);
	intro = caption(container, "carplay_intro");
	step = caption(container, NULL);
	car_box = lv_obj_create(container);
	lv_obj_remove_style_all(car_box);
	lv_obj_set_size(car_box, 154, 154);
	lv_obj_set_scrollable(car_box, false);
	lv_obj_set_style_bg_color(car_box, lv_color_white(), 0);
	lv_obj_set_style_bg_opa(car_box, LV_OPA_COVER, 0);
	lv_obj_set_clickable(car_box, true);
	lv_obj_add_event_cb(car_box, qr_clicked, LV_EVENT_CLICKED, NULL);
	car_qr = lv_qrcode_create(car_box);
	lv_qrcode_set_size(car_qr, 122);
	lv_qrcode_set_dark_color(car_qr, lv_color_black());
	lv_qrcode_set_light_color(car_qr, lv_color_white());
	lv_obj_center(car_qr);
	lv_obj_set_clickable(car_qr, false);
	change_qr = settingsrow_action(container, "carplay_next", qr_clicked, NULL);
	expand = settingsrow_action(container, "carplay_advanced", advanced_clicked, NULL);
	advanced = lv_obj_create(container);
	lv_obj_remove_style_all(advanced);
	lv_obj_set_size(advanced, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_scrollable(advanced, false);
	lv_obj_set_flex_flow(advanced, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(advanced, 5, 0);
	reveal = settingsrow_action(advanced, "carplay_details", details_clicked, NULL);
	car_url = caption(advanced, NULL);
	settingsrow_toggle(advanced, "carplay_own_wifi", &car_own, own_changed);
	if (own_wifi()) lv_obj_add_state(car_own, LV_STATE_CHECKED);
	car_note = caption(advanced, own_wifi() ? "carplay_ap_help" : "carplay_help");
#ifdef SONIX_SHINE
	caption(advanced, "carplay_radio");
	settingsrow_toggle(advanced, "carplay_mp3_320", &car_hq, hq_changed);
	caption(advanced, "carplay_radio_help");
	bool hq = config_get_int("carplay", "mp3_320", 0) != 0;
	if (hq) lv_obj_add_state(car_hq, LV_STATE_CHECKED);
	carplay_set_radio_kbps(hq ? 320 : 192);
#endif
	settingsrow_action(advanced, "carplay_forget", forget_receiver, NULL);
	lv_obj_add_event_cb(carplay_screen, car_loaded, LV_EVENT_SCREEN_LOADED, NULL);
	lv_obj_add_event_cb(carplay_screen, leaving, LV_EVENT_SCREEN_UNLOAD_START, NULL);
	car_off();
	collapse();
#endif
}
