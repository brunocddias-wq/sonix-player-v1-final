#include "dachub.h"

#include "src/gui/audio/dacpage.h"
#include "src/gui/bluetooth/btsettings.h"
#include "src/gui/wireless/airplay.h"
#include "src/gui/wireless/carplay.h"
#include "src/gui/wireless/dlna.h"
#include "src/gui/wireless/sonixlink.h"
#include "src/gui/wireless/wifisettings.h"
#include "src/gui/wireless/wifitransfer.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/gridpage.h"
#include "src/gui/shell/manual.h"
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

// Everything that connects the player to something else, in one place: the
// cables and radios that make it a sound card or a speaker (USB DAC, Bluetooth,
// AirPlay, DLNA), the phone pages (CarPlay / browser) and the two ways files
// and the companion app reach it (Wi-Fi transfer, SonixLink). Streaming keeps
// the content services. The order follows how often each is reached for.
typedef struct {
	const char *label;
	const lv_image_dsc_t *art;
	const lv_image_dsc_t *glyph;
	theme_semantic_t tone;
	lv_obj_t **target;
	void (*action)(void);
} connection_t;

// Both DACs (cable, then Bluetooth) lead, side by side, with Wi-Fi under the
// cable one and the Bluetooth output for headphones under the Bluetooth DAC;
// the remaining connections follow, CarPlay last.
static const connection_t CONNECTIONS[] = {
	{"dac_tile_usb", &icon_menu_dac, &icon_usbaudioout, THEME_SEMANTIC_CYAN, &dacpage_screen, NULL},
	{"dac_tile_receiver", &icon_menu_bluetooth, &icon_bluetooth, THEME_SEMANTIC_PURPLE, NULL, open_bluetooth_dac},
	{"wi_fi", &icon_menu_wifi_settings, &icon_wifi, THEME_SEMANTIC_BLUE, &wifisettings_screen, NULL},
	{"bluetooth", &icon_menu_bluetooth, &icon_bluetooth, THEME_SEMANTIC_PURPLE, &btsettings_screen, NULL},
	{"airplay", &icon_menu_airplay, &icon_airplay_quick, THEME_SEMANTIC_CYAN, &airplay_screen, NULL},
	{"dlna", &icon_menu_dlna, &icon_dlna_quick, THEME_SEMANTIC_BLUE, &dlna_screen, NULL},
	{"transfer", &icon_menu_wifi_transfer, &icon_wifi_transfer_quick, THEME_SEMANTIC_GREEN, &wifitransfer_screen, NULL},
	{"sonixlink", &icon_menu_sonixlink, &icon_sonixlink_quick, THEME_SEMANTIC_AMBER, &sonixlink_screen, NULL},
	{"carplay", &icon_menu_carplay, &icon_carplay_glyph, THEME_SEMANTIC_GREEN, &carplay_screen, NULL},
};
#define CONNECTION_COUNT ((int)(sizeof(CONNECTIONS) / sizeof(CONNECTIONS[0])))

static void connection_row_cb(lv_event_t *e) {
	const connection_t *c = lv_event_get_user_data(e);
	if (c->action) {
		c->action();
	} else {
		switch_screen(*c->target);
	}
}

// Grid themes keep the tiles; list themes get the same destinations as rows,
// like Streaming and More, so a theme's shape is the same on every menu.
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
	grid_entry_t entries[CONNECTION_COUNT];
	for (int i = 0; i < CONNECTION_COUNT; i++) {
		entries[i] = (grid_entry_t){CONNECTIONS[i].label, CONNECTIONS[i].art, CONNECTIONS[i].target, CONNECTIONS[i].action};
	}
	dac_grid = gridpage_build(dachub_screen, cfg, entries, CONNECTION_COUNT, 2, 3, true);
	if (bp_is_tempotec_v1()) {
		dac_list = settingsrow_page(dachub_screen, cfg, "connections");
		player_sheet_attach_drag(dac_list, true);
		for (int i = 0; i < CONNECTION_COUNT; i++) {
			lv_obj_t *row = settingsrow_add(dac_list, CONNECTIONS[i].label, NULL, connection_row_cb, (void *)&CONNECTIONS[i]);
			settingsrow_add_icon(row, CONNECTIONS[i].glyph, CONNECTIONS[i].tone);
		}
	} else {
		settingsrow_title(dachub_screen, cfg, "connections");
	}
	manual_attach_help(dachub_screen, NULL, cfg, "connections", 0, 0);
	dachub_refresh_theme();
	theme_register_refresh(dachub_refresh_theme);
	player_sheet_attach_drag(dachub_screen, true);
	switcher_attach_back_gesture(dachub_screen);
}
