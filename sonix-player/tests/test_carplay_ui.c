#include <stdio.h>
// Exercise the firmware callback on a real LVGL switch without a Wi-Fi driver.
#include <assert.h>
#include "src/gui/wireless/carplay.c"
static bool page_active, bt_hold;
void bluetooth_carplay_hold(bool active) { bt_hold = active; }
bool wifitransfer_running(void) { return page_active; }
bool wifi_get_enabled(void) { return true; }
void wifi_set_enabled_transient(bool on) { (void)on; }
bool wifi_busy(void) { return false; }
bool wifi_available(void) { return true; }
long config_get_int(const char *s, const char *k, long fallback) { (void)s; (void)k; (void)fallback; return 0; }
void config_set_int(const char *s, const char *k, long v) { (void)s; (void)k; (void)v; }
bool config_save(void) { return true; }

lv_font_t font_ui_14;
static const char *address;
static const char *notice;
bool wifi_interface_address(char *out, size_t size) {
	snprintf(out, size, "%s", address);
	return true;
}
void gui_notify_popup(const char *message) { notice = message; }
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
	car_off();
	assert(lv_obj_is_hidden(car_box));
	page_active = true;
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(notice && !strcmp(notice, "carplay_conflict") && !*car_ip);
	page_active = false;
	lv_obj_add_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(!strcmp(address, car_ip));
	car_loaded(NULL);
	assert(carplay_running() && bt_hold);
	assert(!lv_obj_is_hidden(car_box) && strstr(lv_label_get_text(car_url), address));
	lv_obj_remove_state(car_toggle, LV_STATE_CHECKED);
	lv_obj_send_event(car_toggle, LV_EVENT_VALUE_CHANGED, NULL);
	assert(lv_obj_is_hidden(car_box) && !*lv_label_get_text(car_url) && !*car_ip);
	assert(!bt_hold && !carplay_running());
	puts("PASS CarPlay LAB toggle, conflict, QR, URL, stop");
	return 0;
}
