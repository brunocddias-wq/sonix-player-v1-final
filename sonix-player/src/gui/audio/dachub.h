#ifndef GUI_DACHUB_H
#define GUI_DACHUB_H

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The Connections page the home tile opens: DAC (USB), Bluetooth (and its
// receiver), phone / CarPlay, AirPlay, DLNA, file transfer, SonixLink and
// Wi-Fi, laid out like the Music and Streaming pages.
extern lv_obj_t *dachub_screen;

void dachub_init(gui_config_t *cfg);

#endif /* GUI_DACHUB_H */
