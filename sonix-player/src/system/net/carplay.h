#pragma once
#include <stdbool.h>
#include <stddef.h>
#ifndef HOST_BUILD
bool carplay_running(void);
bool carplay_start(const char *ip, char *url, size_t size);
void carplay_stop(void);
#ifdef SONIX_SHINE
const char *carplay_radio_password(void);
void carplay_set_radio_kbps(int kbps);
#endif
const char *carplay_pin(void);
bool carplay_forget(void);
void carplay_flush(void);
void carplay_feed(const char *path, const void *pcm, size_t frames, int channels, int bits, int rate);
#else
static inline bool carplay_running(void) { return false; }
static inline void carplay_flush(void) {}
#endif
