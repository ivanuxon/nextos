/* SPDX-License-Identifier: MIT */
#include "wallpaper.h"
#include "wallpaper_data.h"
#include "wallpaper_custom_data.h"

static int selected_wallpaper = NEXTOS_WALLPAPER_DEFAULT;

int wallpaper_set(int id) {
    if (id != NEXTOS_WALLPAPER_DEFAULT && id != NEXTOS_WALLPAPER_CUSTOM) return 0;
    selected_wallpaper = id;
    return 1;
}
int wallpaper_get(void) { return selected_wallpaper; }
const uint32_t *wallpaper_pixels_get(void) {
    return selected_wallpaper == NEXTOS_WALLPAPER_CUSTOM
        ? custom_wallpaper_pixels : wallpaper_pixels;
}
uint32_t wallpaper_width(void) {
    return selected_wallpaper == NEXTOS_WALLPAPER_CUSTOM
        ? CUSTOM_WALLPAPER_W : WALLPAPER_W;
}
uint32_t wallpaper_height(void) {
    return selected_wallpaper == NEXTOS_WALLPAPER_CUSTOM
        ? CUSTOM_WALLPAPER_H : WALLPAPER_H;
}
