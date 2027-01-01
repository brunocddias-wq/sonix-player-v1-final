#pragma once
#include "home_style.h"
#include "theme.h"

// Resolve only on construction or a style change, never in the draw path.
// A manually selected different theme keeps its original layout and colours.
static inline int profile_style(void) {
	static const theme_kind_t base[] = {THEME_KIND_DARK, THEME_KIND_LIQUID_GLASS,
		THEME_KIND_LIQUID_GLASS, THEME_KIND_AMBER_ON_BLACK, THEME_KIND_OLED,
		THEME_KIND_DARK, THEME_KIND_TOKYO_NIGHT, THEME_KIND_DARK};
	int id = home_style();
	return id && theme_get_kind() == base[id] ? id : 0;
}

static inline int profile_radius(int style, int fallback) {
	static const unsigned char radius[] = {0, 18, 22, 4, 2, 0, 16, 9};
	static const unsigned char shape[] = {0, 4, 12, 22};
	int facet = ui_card_shape();
	if (facet) return shape[facet];
	return style ? radius[style] : fallback;
}

static inline bool profile_list_menu(void) {
	int mode = ui_layout_mode();
	if (mode) return mode == FACET_LAYOUT_LIST;
	int id = profile_style();
	return id != 1 && id != 4 && id != 7 && theme_uses_function_glyphs();
}
