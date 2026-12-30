#include "carplay.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/lang.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/net/carplay.h"
#include "src/system/net/wifi.h"
#include "src/system/net/wifitransfer.h"
#include <string.h>

lv_obj_t *carplay_screen;
#ifndef HOST_BUILD
static lv_obj_t *car_toggle, *car_box, *car_qr, *car_url;
static char car_ip[16];

static void car_off(void) {
	carplay_stop();
	bluetooth_carplay_hold(false);
	car_ip[0] = 0;
	lv_obj_remove_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_set_hidden(car_box, true);
	lv_obj_set_hidden(car_url, true);
	lv_label_set_text(car_url, "");
}

static void forget_receiver(lv_event_t *event) {
	(void)event;
	car_off();
	if (!carplay_forget()) gui_notify_popup("carplay_reconnect");
}

static void car_changed(lv_event_t *event) {
	(void)event;
	if (!lv_obj_has_state(car_toggle, LV_STATE_CHECKED)) {
		car_off();
		return;
	}
	char url[96];
	if (wifitransfer_running() || !wifi_interface_address(car_ip, sizeof(car_ip)) ||
		!carplay_start(car_ip, url, sizeof(url))) {
		car_off();
		gui_notify_popup(wifitransfer_running() ? "carplay_conflict" : "enable_wi_fi_first");
		return;
	}
	bluetooth_carplay_hold(true);
	lv_obj_set_hidden(car_box, lv_qrcode_update(car_qr, url, strlen(url)) != LV_RESULT_OK);
#ifdef SONIX_SHINE
	if (*carplay_radio_password())
		lv_label_set_text_fmt(car_url, "PIN %s\nAmperfy · Subsonic\nhttp://%s:4398\nsonix\n%s",
		                      carplay_pin(), car_ip, carplay_radio_password());
	else
#endif
		lv_label_set_text_fmt(car_url, "PIN %s\n%s", carplay_pin(), url);
	lv_obj_set_hidden(car_url, false);
}

static void car_loaded(lv_event_t *event) {
	(void)event;
	char ip[16];
	if (*car_ip && (!wifi_interface_address(ip, sizeof(ip)) || strcmp(ip, car_ip))) {
		car_off();
		gui_notify_popup("carplay_reconnect");
	}
}
#endif

void carplay_page_init(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(carplay_screen, cfg, "carplay");
	lv_obj_set_style_pad_row(container, 2, 0);
#ifdef HOST_BUILD
	lv_obj_t *note = lv_label_create(container);
	lv_label_set_text(note, tr("wifitransfer_unavailable"));
#else
	settingsrow_toggle(container, "carplay_lab", &car_toggle, car_changed);
	car_box = lv_obj_create(container);
	lv_obj_remove_style_all(car_box);
	lv_obj_set_size(car_box, 167, 167);
	lv_obj_set_scrollable(car_box, false);
	lv_obj_set_style_bg_color(car_box, lv_color_white(), 0);
	lv_obj_set_style_bg_opa(car_box, LV_OPA_COVER, 0);
	car_qr = lv_qrcode_create(car_box);
	lv_qrcode_set_size(car_qr, 135);
	lv_qrcode_set_dark_color(car_qr, lv_color_black());
	lv_qrcode_set_light_color(car_qr, lv_color_white());
	lv_obj_center(car_qr);
	car_url = lv_label_create(container);
	lv_obj_set_width(car_url, lv_pct(100));
	lv_obj_add_style(car_url, &theme_style_text, 0);
	lv_obj_set_style_text_font(car_url, &font_ui_14, 0);
	lv_obj_set_style_text_align(car_url, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_add_event_cb(carplay_screen, car_loaded, LV_EVENT_SCREEN_LOADED, NULL);
	car_off();
	lv_obj_t *note = lv_label_create(container);
	lv_label_set_text(note, tr("carplay_help"));
	settingsrow_add(container, "carplay_forget", NULL, forget_receiver, NULL);
#endif
	lv_obj_set_width(note, lv_pct(100));
	lv_obj_add_style(note, &theme_style_text, 0);
	lv_obj_set_style_text_font(note, &font_ui_14, 0);
	lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_CENTER, 0);
}
