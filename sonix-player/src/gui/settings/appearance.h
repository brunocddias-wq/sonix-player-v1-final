#ifndef APPEARANCE_H
#define APPEARANCE_H

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The advanced editors are shared with the stand-alone appearance page.
void appearance_section(lv_obj_t *parent, const char *key);

extern lv_obj_t *appearance_screen;

void appearance_init(gui_config_t *cfg);
void appearance_sync_profile(void);

#endif /* APPEARANCE_H */
