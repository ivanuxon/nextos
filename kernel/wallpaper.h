/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_WALLPAPER_H
#define NEXTOS_WALLPAPER_H
#include <stdint.h>
#define NEXTOS_WALLPAPER_DEFAULT 0
#define NEXTOS_WALLPAPER_CUSTOM  1
int wallpaper_set(int id);
int wallpaper_get(void);
const uint32_t *wallpaper_pixels_get(void);
uint32_t wallpaper_width(void);
uint32_t wallpaper_height(void);
#endif
