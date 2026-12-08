/* SPDX-License-Identifier: MIT */
#ifndef NXOS_NWM_H
#define NXOS_NWM_H
#include "n11.h"
#include "gfx.h"
#define NWM_MAX_WINDOWS 16u
#define NWM_TITLE_HEIGHT 28
#define NWM_RESIZE_GRIP 14
enum nwm_window_flags { NWM_WINDOW_VISIBLE=1u, NWM_WINDOW_RESIZABLE=2u,
                        NWM_WINDOW_DECORATED=4u, NWM_WINDOW_FIXED=8u, NWM_WINDOW_DRAGGABLE=16u };
struct nwm_window {
    uint32_t id;
    n11_client_id client;
    n11_surface_id surface;
    struct rect bounds;
    int32_t source_x, source_y;
    uint32_t flags;
    uint32_t min_width,min_height;
    uint8_t alive;
};
void nwm_init(void);
uint32_t nwm_window_create(n11_client_id client,n11_surface_id surface,
                           struct rect bounds,uint32_t flags);
int nwm_window_destroy(uint32_t window);
int nwm_window_move(uint32_t window,int x,int y);
int nwm_window_resize(uint32_t window,int width,int height);
int nwm_window_set_source(uint32_t window,int source_x,int source_y);
int nwm_window_focus(uint32_t window);
uint32_t nwm_focused_window(void);
const struct nwm_window *nwm_window_get(uint32_t window);
uint32_t nwm_window_at(int x,int y);
void nwm_set_screen(uint32_t width,uint32_t height);
int nwm_pointer(int x,int y,int left_down,int left_pressed,int left_released);
int nwm_pointer_captured(void);
void nwm_compose(void);
#endif
