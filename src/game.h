#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#ifdef PICO_ON_DEVICE
#include "pico.h"
#define FAST(x) __no_inline_not_in_flash_func(x)
#else
#define FAST(x) x
#endif
#define WIN_SIZE 16384
void game_window_init(uint8_t *win);
extern int game_us, game_mhz;
/* vbl: PAL frame counter; kb: keys, see boot.asx */
void game_frame(uint8_t *win, uint32_t vbl, uint8_t kb, int fps);
#endif
