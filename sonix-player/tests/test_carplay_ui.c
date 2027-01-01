#include <stdio.h>
// Exercise the firmware callback on a real LVGL switch without a Wi-Fi driver.
#include <assert.h>
#include "src/gui/wireless/carplay.c"
static bool page_active, bt_hold;
void bluetooth_carplay_hold(bool active) { bt_hold = active; }
bool wifitransfer_running(void) { return page_active; }
static bool transfer_busy;
bool wifitransfer_busy(void) { return transfer_busy; }
void wifitransfer_page_stop(void) { page_active = false; }
bool wifi_get_enabled(void) { return true; }
void wifi_set_enabled_transient(bool on) { (void)on; }
bool wifi_busy(void) { return false; }
bool wifi_available(void) { return true; }
long config_get_int(const char *s, const char *k, long fallback) { (void)s; (void)k; (void)fallback; return 0; }
void config_set_int(const char *s, const char *k, long v) { (void)s; (void)k; (void)v; }
bool config_save(void) { return true; }

const char *tr(const char *key) { return key; }
lv_font_t font_ui_14;
static const char *address;
static const char *notice;
bool wifi_interface_address(char *out, size_t size) {
	snprintf(out, size, "%s", address);
	return true;
}
static bool saw_closed, saw_busy;
void gui_notify_popup(const char *message) {
	notice = message;
	if (!strcmp(message, "carplay_transfer_closed")) saw_closed = true;
	if (!strcmp(message, "carplay_transfer_busy")) saw_busy = true;
}
const char *storage_sd_root(void) { return "/sd"; }

int main(int argc, char **argv) {
	assert(argc == 2);
	address = argv[1];
	lv_init();
	font_ui_14 = lv_font_montserrat_14;
	lv_display_create(240, 320);
	lv_obj_t *screen = lv_screen_active();
	car_toggle = lv_switch_create(screen);
	lv_obj_add_event_cb(car_toggle, car_changed, LV_EVENT_VALUE_CHANGED, NULL);
	car_box = lv_obj_create(screen);
	car_qr = lv_qrcode_create(car_box);
	lv_qrcode_set_size(car_qr, 135);
	car_url = lv_label_create(screen);
	carplay_screen = body = screen;
	step = lv_label_create(screen);
	intro = lv_label_create(screen);
	advanced = lv_obj_create(screen);
	reveal = lv_obj_create(advanced);
	expand = lv_obj_create(screen);
	change_qr = lv_obj_create(screen);
	lv_label_create(change_qr);
	lv_label_create(expand);
	lv_label_create(reveal);
	car_off();
	assert(lv_obj_is_hidden(car_box));
	// A file in flight is never cut: CarPlay stays off and says why.
	page_active = true;
	transfer_busy = true;
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(saw_busy && !*car_ip && page_active);
	assert(!lv_obj_has_state(car_toggle, LV_STATE_CHECKED) && !carplay_page_release());
	// An idle transfer session is closed by the correct flow, then CarPlay starts.
	transfer_busy = false;
	notice = NULL;
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(!page_active && saw_closed);
	assert(!strcmp(address, car_ip));
	car_loaded(NULL);
	assert(carplay_running() && bt_hold);
	assert(!lv_obj_is_hidden(car_box) && lv_obj_is_hidden(car_url));
	assert(lv_obj_is_hidden(change_qr) && !*lv_label_get_text(car_url));
	advanced_clicked(NULL);
	details_clicked(NULL);
	assert(strstr(lv_label_get_text(car_url), address));
	assert(strstr(lv_label_get_text(car_url), "/app/"));
	assert(!strstr(lv_label_get_text(car_url), car_page_url));
	leaving(NULL);
	assert(!*lv_label_get_text(car_url) && lv_obj_is_hidden(advanced));
	assert(carplay_running() && bt_hold);
	strcpy(ap_join, "WIFI:T:WPA;S:Example;P:DEMO-ONLY;;");
	show_qr();
	assert(!lv_obj_is_hidden(change_qr) && !strcmp(lv_label_get_text(step), "carplay_join"));
	qr_clicked(NULL);
	assert(qr_shows_page && !strcmp(lv_label_get_text(step), "carplay_open"));
	qr_clicked(NULL);
	assert(!qr_shows_page);
	ap_join[0] = 0;
	lv_obj_remove_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(lv_obj_is_hidden(car_box) && !*lv_label_get_text(car_url) && !*car_ip);
	assert(!bt_hold && !carplay_running());
	// The transfer page turns CarPlay off through the same flow.
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(carplay_running() && carplay_page_release());
	assert(!carplay_running() && !bt_hold && !lv_obj_has_state(car_toggle, LV_STATE_CHECKED));
	puts("PASS CarPlay LAB toggle, conflict, QR, URL, stop");
	return 0;
}
