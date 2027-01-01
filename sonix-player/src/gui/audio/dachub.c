#include "dachub.h"

#include "src/gui/audio/dacpage.h"
#include "src/gui/bluetooth/btsettings.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/gridpage.h"
#include "src/gui/board_profile.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/profile_style.h"
#include "src/gui/shell/theme.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"

lv_obj_t *dachub_screen;

// Receiver mode needs the radio checked first, so it is an action, not a page.
static void open_bluetooth_dac(void) { btsettings_open_receiver(); }

static lv_obj_t *dac_grid;
static lv_obj_t *dac_list;

static void dac_usb_cb(lv_event_t *e) {
	(void)e;
	switch_screen(dacpage_screen);
}

static void dac_bluetooth_cb(lv_event_t *e) {
	(void)e;
	open_bluetooth_dac();
}

// Grid themes keep the two tiles; list themes get the same two destinations as
// rows, like Streaming and More, so a theme's shape is the same on every menu.
static void dachub_refresh_theme(void) {
	bool list = bp_is_tempotec_v1() && profile_list_menu();
	if (dac_grid) {
		lv_obj_set_hidden(dac_grid, list);
	}
	if (dac_list) {
		lv_obj_set_hidden(dac_list, !list);
	}
}

void dachub_init(gui_config_t *cfg) {
	if (!dachub_screen) {
		dachub_screen = lv_obj_create(NULL);
	}
	const grid_entry_t entries[] = {
		{"dac_tile_usb", &icon_menu_dac, &dacpage_screen, NULL},
		{"dac_tile_bluetooth", &icon_menu_bluetooth, NULL, open_bluetooth_dac},
	};
	dac_grid = gridpage_build(dachub_screen, cfg, entries, (int)(sizeof(entries) / sizeof(entries[0])), 2, 3, true);
	if (bp_is_tempotec_v1()) {
		dac_list = settingsrow_page(dachub_screen, cfg, "dac");
		player_sheet_attach_drag(dac_list, true);
		lv_obj_t *usb = settingsrow_add(dac_list, "dac_tile_usb", NULL, dac_usb_cb, NULL);
		settingsrow_add_icon(usb, &icon_usbaudioout, THEME_SEMANTIC_CYAN);
		lv_obj_t *bt = settingsrow_add(dac_list, "dac_tile_bluetooth", NULL, dac_bluetooth_cb, NULL);
		settingsrow_add_icon(bt, &icon_bluetooth, THEME_SEMANTIC_PURPLE);
	} else {
		settingsrow_title(dachub_screen, cfg, "dac");
	}
	dachub_refresh_theme();
	theme_register_refresh(dachub_refresh_theme);
	player_sheet_attach_drag(dachub_screen, true);
	switcher_attach_back_gesture(dachub_screen);
}
