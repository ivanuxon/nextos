/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_GUI_H
#define NEXTOS_GUI_H

#include <stdint.h>
#include "gfx.h"

/* Stable drawing/input contract for native NextOS GUI applications. */
#define GUI_COLOR_DESKTOP 0x101827u
#define GUI_COLOR_PANEL   0x182338u
#define GUI_COLOR_WINDOW  0x202D42u
#define GUI_COLOR_TITLE   0x263B59u
#define GUI_COLOR_ACCENT  0x3478F6u
#define GUI_COLOR_TEXT    0xF1F5FCu
#define GUI_COLOR_MUTED   0xA8B5C8u
#define GUI_COLOR_BORDER  0x3A4B64u
#define GUI_COLOR_FIELD   0x111B2Bu

struct gui_context {
    int mouse_x;
    int mouse_y;
    int mouse_pressed;       /* one-frame left-button press */
    int mouse_down;
    int focused;
};

void gui_begin(const struct gui_context *ctx);
void gui_end(void);
void gui_window(struct rect bounds, const char *title);
void gui_label(int x, int y, const char *text, uint32_t color);
int gui_button(struct rect bounds, const char *text);
int gui_text_field(struct rect bounds, const char *text, int focused);
void gui_separator(int x, int y, int width);
int gui_point_in(struct rect bounds, int x, int y);

#endif
