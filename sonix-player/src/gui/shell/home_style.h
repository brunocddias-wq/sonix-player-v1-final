#pragma once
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
