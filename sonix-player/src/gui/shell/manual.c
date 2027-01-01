#include "manual.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/library/music.h"
#include "src/gui/library/browser.h"
#include "src/gui/library/playlistpage.h"
#include "src/gui/library/filespage.h"
#include "src/gui/library/stats.h"
#include "src/gui/library/search.h"
#include "src/gui/library/libraryscan.h"
#include "src/gui/settings/settings.h"
#include "src/gui/settings/musicsettings.h"
#include "src/gui/settings/language.h"
#include "src/gui/settings/powersettings.h"
#include "src/gui/settings/plugins.h"
#include "src/gui/settings/systempage.h"
#include "src/gui/settings/devoptions.h"
#include "src/gui/settings/kblayoutpage.h"
#include "src/gui/settings/remap.h"
#include "src/gui/settings/excludedfolders.h"
#include "src/gui/settings/artistexceptions.h"
#include "src/gui/settings/processespage.h"
#include "src/gui/settings/bootpicpage.h"
#include "src/gui/settings/iconsetpage.h"
#include "src/gui/settings/glassbgpage.h"
#include "src/gui/settings/themefilepage.h"
#include "src/gui/settings/ccsettings.h"
#include "src/gui/bluetooth/btsettings.h"
#include "src/gui/bluetooth/btaudio.h"
#include "src/gui/bluetooth/btreceiverpage.h"
#include "src/gui/bluetooth/airpodspage.h"
#include "src/gui/wireless/wifisettings.h"
#include "src/gui/wireless/wireless.h"
#include "src/gui/notes/notes.h"
#include "src/gui/vault/vaultpage.h"
#include "src/gui/ebook/ebookpage.h"
#include "src/gui/ebook/ebooksettings.h"
#include "src/gui/gearboy/gearboypage.h"
#include "src/gui/gearboy/gearboysettings.h"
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
	{"sound", "manual_ch_sound"},
	{"scrobble", "manual_ch_scrobble"},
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

// Screens that already carry a "?", so the table below and the pages that add
// their own never put two on one page.
#define HELP_MAX 96
static lv_obj_t *helped[HELP_MAX];
static int helped_count;

static bool help_has(lv_obj_t *screen) {
	for (int i = 0; i < helped_count; i++) {
		if (helped[i] == screen) {
			return true;
		}
	}
	return false;
}

lv_obj_t *manual_attach_help(lv_obj_t *screen, lv_obj_t *title, gui_config_t *cfg, const char *chapter, int slot,
							 int other_buttons) {
	if (helped_count < HELP_MAX) {
		helped[helped_count++] = screen;
	}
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

// The corner places already taken on this page: the buttons the page put in
// the corner itself, found by where they sit, so the "?" can close the row
// without the page having to say how many it has.
static int corner_slots_used(lv_obj_t *screen, gui_config_t *cfg) {
	int size = settingsrow_corner_button_size(cfg);
	int step = size + settingsrow_corner_button_gap(cfg);
	int top = cfg->padding + cfg->top_bar_height;
	int used = 0;
	uint32_t count = lv_obj_get_child_count(screen);
	for (uint32_t i = 0; i < count; i++) {
		lv_obj_t *child = lv_obj_get_child(screen, (int32_t)i);
		if (lv_obj_get_style_align(child, LV_PART_MAIN) != LV_ALIGN_TOP_RIGHT ||
			lv_obj_get_style_y(child, LV_PART_MAIN) != top || lv_obj_get_style_width(child, LV_PART_MAIN) != size) {
			continue;
		}
		int slot = (-lv_obj_get_style_x(child, LV_PART_MAIN) - cfg->padding + step / 2) / step;
		if (slot + 1 > used) {
			used = slot + 1;
		}
	}
	return used;
}

lv_obj_t *manual_attach_help_auto(lv_obj_t *screen, gui_config_t *cfg, const char *chapter) {
	if (!screen || !cfg || !chapter || help_has(screen)) {
		return NULL;
	}
	int used = corner_slots_used(screen, cfg);
	// Only a real page heading is narrowed: the first label of a page without
	// one can be anything.
	lv_obj_t *title = settingsrow_page_title(screen);
	if (title && (lv_obj_get_style_align(title, LV_PART_MAIN) != LV_ALIGN_TOP_LEFT ||
				  lv_obj_get_style_x(title, LV_PART_MAIN) != settingsrow_header_text_left(cfg))) {
		title = NULL;
	}
	return manual_attach_help(screen, title, cfg, chapter, used, used);
}

// Every function's main page, and the chapter that explains it. Pages that are
// built later, or that place their own "?" (the streaming pages, the audiobook
// centre, CarPlay and so on), are not listed.
typedef struct {
	const char *name; // the emulator's navigation name, "help:<name>"
	lv_obj_t **screen;
	const char *chapter;
} help_page_t;

static const help_page_t HELP_PAGES[] = {
	{"music", &music_screen, "music"},
	{"browser", &browser_screen, "music"},
	{"playlists", &playlistpage_screen, "music"},
	{"files", &filespage_screen, "tools"},
	{"stats", &stats_screen, "music"},
	{"search", &search_screen, "music"},
	{"libraryscan", &libraryscan_screen, "music"},
	{"settings", &settings_screen, "system"},
	{"musicsettings", &musicsettings_screen, "sound"},
	{"language", &language_screen, "system"},
	{"power", &powersettings_screen, "system"},
	{"plugins", &plugins_screen, "system"},
	{"system", &systempage_screen, "system"},
	{"sysinfo", &sysinfo_screen, "system"},
	{"devoptions", &devoptions_screen, "system"},
	{"keyboard", &kblayoutpage_screen, "system"},
	{"remap", &remap_screen, "system"},
	{"cc", &ccsettings_screen, "system"},
	{"excluded", &excludedfolders_screen, "music"},
	{"artistexc", &artistexceptions_screen, "music"},
	{"processes", &processespage_screen, "tools"},
	{"bootpic", &bootpicpage_screen, "personalize"},
	{"iconset", &iconsetpage_screen, "personalize"},
	{"glassbg", &glassbgpage_screen, "personalize"},
	{"themefile", &themefilepage_screen, "personalize"},
	{"btsettings", &btsettings_screen, "connections"},
	{"btaudio", &btaudio_screen, "connections"},
	{"btreceiver", &btreceiverpage_screen, "dac"},
	{"airpods", &airpodspage_screen, "connections"},
	{"wifi", &wifisettings_screen, "connections"},
	{"wireless", &wireless_screen, "connections"},
	{"notes", &notes_screen, "tools"},
	{"vault", &vault_screen, "tools"},
	{"ebooks", &ebookpage_screen, "tools"},
	{"ebooksettings", &ebooksettings_screen, "tools"},
	{"gearboy", &gearboypage_screen, "tools"},
	{"gearboysettings", &gearboysettings_screen, "tools"},
};
#define HELP_PAGE_COUNT ((int)(sizeof(HELP_PAGES) / sizeof(HELP_PAGES[0])))

// Pages whose screen is private to their own file say so here instead.
#define REGISTERED_MAX 32
static struct {
	const char *name;
	lv_obj_t *screen;
	const char *chapter;
} registered[REGISTERED_MAX];
static int registered_count;

void manual_register_page(const char *name, lv_obj_t *screen, const char *chapter) {
	if (registered_count < REGISTERED_MAX) {
		registered[registered_count].name = name;
		registered[registered_count].screen = screen;
		registered[registered_count].chapter = chapter;
		registered_count++;
	}
}

void manual_attach_all(gui_config_t *cfg) {
	for (int i = 0; i < HELP_PAGE_COUNT; i++) {
		if (*HELP_PAGES[i].screen) {
			manual_attach_help_auto(*HELP_PAGES[i].screen, cfg, HELP_PAGES[i].chapter);
		}
	}
	for (int i = 0; i < registered_count; i++) {
		manual_attach_help_auto(registered[i].screen, cfg, registered[i].chapter);
	}
}

lv_obj_t *manual_page_by_name(const char *name) {
	for (int i = 0; i < HELP_PAGE_COUNT; i++) {
		if (name && strcmp(HELP_PAGES[i].name, name) == 0) {
			return *HELP_PAGES[i].screen;
		}
	}
	for (int i = 0; name && i < registered_count; i++) {
		if (strcmp(registered[i].name, name) == 0) {
			return registered[i].screen;
		}
	}
	return NULL;
}
