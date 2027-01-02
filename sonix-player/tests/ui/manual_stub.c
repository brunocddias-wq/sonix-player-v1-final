// The user manual reader is its own page; the tests that build a screen with a
// "?" button only need the names to link.
#include "src/gui/shell/manual.h"

lv_obj_t *manual_screen;
void manual_add_row(lv_obj_t *list, const char *chapter) { (void)list; (void)chapter; }
void manual_init(gui_config_t *cfg) { (void)cfg; }
bool manual_open(const char *chapter) {
	(void)chapter;
	return false;
}
bool manual_place_help(lv_obj_t *button, gui_config_t *cfg, int slot) {
	(void)button; (void)cfg; (void)slot;
	return true;
}
lv_obj_t *manual_attach_help(lv_obj_t *screen, lv_obj_t *title, gui_config_t *cfg, const char *chapter, int slot,
							 int other_buttons) {
	(void)screen; (void)title; (void)cfg; (void)chapter; (void)slot; (void)other_buttons;
	return NULL;
}
lv_obj_t *manual_attach_help_auto(lv_obj_t *screen, gui_config_t *cfg, const char *chapter) {
	(void)screen; (void)cfg; (void)chapter;
	return NULL;
}
void manual_attach_all(gui_config_t *cfg) { (void)cfg; }
lv_obj_t *manual_page_by_name(const char *name) {
	(void)name;
	return NULL;
}
void manual_register_page(const char *name, lv_obj_t *screen, const char *chapter) {
	(void)name; (void)screen; (void)chapter;
}
