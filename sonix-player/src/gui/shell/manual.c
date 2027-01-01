#include "manual.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/library/textview.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/gui.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/lang.h"
#include "src/system/core/respath.h"
#include "src/system/text/textfile.h"

lv_obj_t *manual_screen;

#define MANUAL_DIR SONIX_RESOURCE_DIR "/manual"
#define MANUAL_MAX_BYTES (24 * 1024)

// Chapter id = file name = the part after "manual_ch_" in the language file.
// The order is the order of the index.
typedef struct {
	const char *id;
	const char *title; // language key; also the reader's heading
} chapter_t;

static const chapter_t CHAPTERS[] = {
	{"start", "manual_ch_start"},
	{"music", "manual_ch_music"},
	{"streaming", "manual_ch_streaming"},
	{"subsonic", "manual_ch_subsonic"},
	{"jellyfin", "manual_ch_jellyfin"},
	{"podcasts", "manual_ch_podcasts"},
	{"audiobooks", "manual_ch_audiobooks"},
	{"connections", "manual_ch_connections"},
	{"dac", "manual_ch_dac"},
	{"phone", "manual_ch_phone"},
	{"cast", "manual_ch_cast"},
	{"transfer", "manual_ch_transfer"},
	{"tagmanager", "manual_ch_tagmanager"},
	{"personalize", "manual_ch_personalize"},
	{"system", "manual_ch_system"},
	{"tools", "manual_ch_tools"},
};
#define CHAPTER_COUNT ((int)(sizeof(CHAPTERS) / sizeof(CHAPTERS[0])))

// Portuguese has its own set; every other language reads the English one until
// it gets a translation of the chapters.
static const char *manual_language(void) {
	const char *lang = lang_current();
	return lang && strncmp(lang, "Portugu", 7) == 0 ? "pt" : "en";
}

static const chapter_t *chapter_find(const char *id) {
	for (int i = 0; i < CHAPTER_COUNT; i++) {
		if (strcmp(CHAPTERS[i].id, id) == 0) {
			return &CHAPTERS[i];
		}
	}
	return NULL;
}

static bool chapter_read(const char *id, unsigned char **raw, size_t *len, bool *more) {
	char path[160];
	snprintf(path, sizeof(path), MANUAL_DIR "/%s/%s.txt", manual_language(), id);
	if (textfile_read(path, MANUAL_MAX_BYTES, raw, len, more)) {
		return true;
	}
	snprintf(path, sizeof(path), MANUAL_DIR "/en/%s.txt", id);
	return textfile_read(path, MANUAL_MAX_BYTES, raw, len, more);
}

bool manual_open(const char *chapter) {
	const chapter_t *found = chapter ? chapter_find(chapter) : NULL;
	if (!found) {
		return false;
	}
	unsigned char *raw = NULL;
	size_t len = 0;
	bool more = false;
	if (!chapter_read(chapter, &raw, &len, &more)) {
		gui_notify_popup("manual_unavailable");
		return false;
	}
	char *text = textfile_decode(raw, len);
	free(raw);
	if (!text) {
		return false;
	}
	bool ok = textview_open_text(tr(found->title), text, NULL, more);
	free(text);
	return ok;
}

static void chapter_cb(lv_event_t *e) { manual_open(lv_event_get_user_data(e)); }

void manual_init(gui_config_t *cfg) {
	lv_obj_t *list = settingsrow_page(manual_screen, cfg, "manual_title");
	player_sheet_attach_drag(list, true);
	for (int i = 0; i < CHAPTER_COUNT; i++) {
		settingsrow_add(list, CHAPTERS[i].title, NULL, chapter_cb, (void *)CHAPTERS[i].id);
	}
	switcher_attach_back_gesture(manual_screen);
}

lv_obj_t *manual_attach_help(lv_obj_t *screen, lv_obj_t *title, gui_config_t *cfg, const char *chapter, int slot,
							 int other_buttons) {
	lv_obj_t *button = lv_btn_create(screen);
	settingsrow_place_corner_button(button, cfg, slot);
	lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(button, 0, 0);
	lv_obj_set_style_shadow_width(button, 0, 0);
	lv_obj_set_style_pad_all(button, 0, 0);
	lv_obj_t *mark = lv_label_create(button);
	lv_label_set_text(mark, "?");
	lv_obj_add_style(mark, &theme_style_text, 0);
	lv_obj_set_style_text_font(mark, &font_ui_24, 0);
	lv_obj_center(mark);
	lv_obj_add_event_cb(button, chapter_cb, LV_EVENT_CLICKED, (void *)chapter);
	if (title) {
		settingsrow_title_corner_slots(title, cfg, other_buttons + 1);
	}
	return button;
}
