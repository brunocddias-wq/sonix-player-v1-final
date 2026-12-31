#pragma once
#include "src/gui/shell/gui.h"
void profiles_init(gui_config_t *cfg);
void appearance_profiles_entry(void (*attach)(lv_obj_t *));
