#pragma once
#include "src/gui/shell/gui.h"

extern lv_obj_t *carplay_screen;
void carplay_page_init(gui_config_t *cfg);

// Switching modes. The transfer page turns CarPlay off through the same path as
// its own switch (server, Bluetooth hold, the V1's Wi-Fi and the station Wi-Fi
// it replaced), wherever the page is.
// carplay_page_release(): true if CarPlay was on or still starting and is being
// turned off. carplay_page_settling(): the V1's own Wi-Fi is still being
// brought up or taken down, so the radio is not ready for something else yet.
bool carplay_page_release(void);
bool carplay_page_settling(void);
