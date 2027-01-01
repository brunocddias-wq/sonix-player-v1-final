// The user manual reader is its own page; the tests that build a screen with a
// "?" button only need the names to link.
#include "src/gui/shell/manual.h"

lv_obj_t *manual_screen;
void manual_init(gui_config_t *cfg) { (void)cfg; }
bool manual_open(const char *chapter) {
	(void)chapter;
	return false;
}
lv_obj_t *manual_attach_help(lv_obj_t *screen, lv_obj_t *title, gui_config_t *cfg, const char *chapter, int slot,
							 int other_buttons) {
	(void)screen; (void)title; (void)cfg; (void)chapter; (void)slot; (void)other_buttons;
	return NULL;
}
