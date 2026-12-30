#ifndef RAY_H
#define RAY_H
#include <stdint.h>
#ifdef PICO_ON_DEVICE
#include "pico.h"
#define FAST(x) __no_inline_not_in_flash_func(x)
#else
#define FAST(x) x
#endif
#define WIN_SIZE 16384
void ray_window_init(uint8_t *win);
extern int ray_us, ray_mhz;
/* vbl: PAL frame counter; key: see boot.asx */
void ray_frame(uint8_t *win, uint32_t vbl, uint8_t key, int fps);
#endif
