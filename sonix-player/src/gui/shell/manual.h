#ifndef GUI_MANUAL_H
#define GUI_MANUAL_H

#include <stdbool.h>

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The user manual: one index page (More -> Manual) and, for the chapter
// chosen, the text reader the file manager already uses. Nothing is kept in
// memory between visits: a chapter is a small text file under
// /usr/resource/sonix/manual/<pt|en>/<id>.txt, read when it is opened and handed
// to the reader, which drops it again when the next text replaces it.
//
// The "?" buttons on the screens it explains call manual_open() with the
// chapter id, so going back lands on the page the button was on.

extern lv_obj_t *manual_screen;

void manual_init(gui_config_t *cfg);

// Opens the chapter with this id (see CHAPTERS in manual.c). False, staying
// where it is, when there is no such chapter or its file is missing.
bool manual_open(const char *chapter);
void manual_add_row(lv_obj_t *list, const char *chapter);

// Puts a "?" button in the title row of `screen`, `slot` places from the right
// (0 = the corner), that opens `chapter`. `title` is the page heading, which is
// narrowed to clear the button and the `other_buttons` already on the row.
// Returns the button.
bool manual_place_help(lv_obj_t *button, gui_config_t *cfg, int slot);
lv_obj_t *manual_attach_help(lv_obj_t *screen, lv_obj_t *title, gui_config_t *cfg, const char *chapter, int slot,
							 int other_buttons);

// Same, for a page whose corner already holds buttons of its own: the "?"
// takes the first free place after them and the heading is narrowed to match.
// Nothing happens when the page already has one. NULL then, the button else.
lv_obj_t *manual_attach_help_auto(lv_obj_t *screen, gui_config_t *cfg, const char *chapter);

// The "?" for every function's main page, from one table of screens and
// chapters. Called once, after every page has been built.
void manual_attach_all(gui_config_t *cfg);

// A page whose screen is private to its file: it names itself (`name` is the
// emulator's navigation name) and the "?" is added with the rest.
void manual_register_page(const char *name, lv_obj_t *screen, const char *chapter);

// A page of that table by name (the emulator's navigation), NULL if unknown.
lv_obj_t *manual_page_by_name(const char *name);

#endif /* GUI_MANUAL_H */
