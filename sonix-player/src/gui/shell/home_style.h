#pragma once
#include "src/gui/board_profile.h"
#include "src/system/core/config.h"
#include <string.h>

// IDs are permanent. Never reorder LVGL children: callbacks, custom icons
// and the Music long press are all bound to the original six objects.
static inline int home_style(void) {
	long style = config_get_int("ui", "home_style", 0);
	return style >= 1 && style <= 7 ? (int)style : 0;
}

static inline const char *home_order(const char *s) {
	unsigned seen = 0;
	if (!s || strlen(s) != 6) return "012345";
	for (int i = 0; i < 6; i++) {
		if (s[i] < '0' || s[i] > '5') return "012345";
		seen |= 1u << (s[i] - '0');
	}
	return seen == 63 ? s : "012345";
}

static inline unsigned home_hidden(void) {
	// Settings must always remain reachable, including with a damaged INI.
	return (unsigned)config_get_int("ui", "home_hidden", 0) & 31;
}

static inline bool home_is_list(int style) {
	return style == 3 || style == 5 || style == 6;
}

// ---------------------------------------------------------------------------
// Independent appearance facets. Each one is 0 = "follow the theme" (the
// default every theme ships with); a non-zero value overrides only that one
// aspect, whatever the palette or profile underneath. "Restore theme default"
// clears all four. Persisted in [ui] so they survive updates and restarts.
// ---------------------------------------------------------------------------
enum { FACET_LAYOUT_THEME = 0, FACET_LAYOUT_GRID = 1, FACET_LAYOUT_LIST = 2 };
enum { FACET_CARDS_THEME = 0, FACET_CARDS_SQUARE = 1, FACET_CARDS_SOFT = 2, FACET_CARDS_ROUND = 3 };
enum { FACET_ICONS_THEME = 0, FACET_ICONS_CLASSIC = 1, FACET_ICONS_GLYPH = 2 };
enum { FACET_WALL_THEME = 0, FACET_WALL_DEFAULT = 1, FACET_WALL_ORBIT = 2 };

static inline int ui_facet(const char *key, int max) {
	long v = config_get_int("ui", key, 0);
	return v >= 1 && v <= max ? (int)v : 0;
}
static inline int ui_layout_mode(void) { return ui_facet("layout_mode", 2); }
static inline int ui_card_shape(void) { return ui_facet("card_shape", 3); }
static inline int ui_icon_mode(void) { return ui_facet("icon_mode", 2); }
static inline int ui_wallpaper_mode(void) { return ui_facet("wallpaper_mode", 2); }

// Home layout decision: the facet wins, otherwise the profile's own.
static inline bool home_layout_is_list(int style) {
	int mode = ui_layout_mode();
	return mode ? mode == FACET_LAYOUT_LIST : home_is_list(style);
}

// Grande / Compacto, decided in one place. Compacto (large_menu = false) is
// the dense density every list, grid page and the home read from; the setting
// itself lives in [ui] so it is independent of the theme and survives updates.
static inline bool ui_density_dense(void) {
	return bp_is_tempotec_v1() && !config_get_bool("ui", "large_menu", true);
}
