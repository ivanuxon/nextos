/* SPDX-License-Identifier: MIT */
#include "gui.h"

static struct gui_context current;

int gui_point_in(struct rect r, int x, int y) {
    return rect_contains(r, x, y);
}

void gui_begin(const struct gui_context *ctx) {
    if (ctx) current = *ctx;
    else {
        current.mouse_x = current.mouse_y = 0;
        current.mouse_pressed = current.mouse_down = current.focused = 0;
    }
}

void gui_end(void) { }

void gui_window(struct rect r, const char *title) {
    if (r.w <= 0 || r.h <= 0) return;
    gfx_fill(r.x, r.y, r.w, r.h, GUI_COLOR_WINDOW);
    gfx_fill(r.x, r.y, r.w, 27, GUI_COLOR_TITLE);
    gfx_fill(r.x, r.y, r.w, 1, GUI_COLOR_BORDER);
    gfx_fill(r.x, r.y + r.h - 1, r.w, 1, GUI_COLOR_BORDER);
    gfx_fill(r.x, r.y, 1, r.h, GUI_COLOR_BORDER);
    gfx_fill(r.x + r.w - 1, r.y, 1, r.h, GUI_COLOR_BORDER);
    if (title) gui_label(r.x + 10, r.y + 9, title, GUI_COLOR_TEXT);
}

void gui_label(int x, int y, const char *text, uint32_t color) {
    if (text) gfx_text_overlay(x, y, text, color);
}

int gui_button(struct rect r, const char *text) {
    int hover = gui_point_in(r, current.mouse_x, current.mouse_y);
    uint32_t fill = hover ? 0x416FC0u : GUI_COLOR_PANEL;
    gfx_fill(r.x, r.y, r.w, r.h, fill);
    gfx_fill(r.x, r.y, r.w, 1, GUI_COLOR_BORDER);
    gfx_fill(r.x, r.y + r.h - 1, r.w, 1, GUI_COLOR_BORDER);
    gfx_fill(r.x, r.y, 1, r.h, GUI_COLOR_BORDER);
    gfx_fill(r.x + r.w - 1, r.y, 1, r.h, GUI_COLOR_BORDER);
    if (text) {
        int tx = r.x + (r.w - (int)__builtin_strlen(text) * GFX_ADVANCE) / 2;
        int ty = r.y + (r.h - GFX_GLYPH_H) / 2;
        gui_label(tx, ty, text, GUI_COLOR_TEXT);
    }
    return hover && current.mouse_pressed;
}

int gui_text_field(struct rect r, const char *text, int focused) {
    gfx_fill(r.x, r.y, r.w, r.h, GUI_COLOR_FIELD);
    uint32_t border = focused ? GUI_COLOR_ACCENT : GUI_COLOR_BORDER;
    gfx_fill(r.x, r.y, r.w, 1, border);
    gfx_fill(r.x, r.y + r.h - 1, r.w, 1, border);
    gfx_fill(r.x, r.y, 1, r.h, border);
    gfx_fill(r.x + r.w - 1, r.y, 1, r.h, border);
    if (text) gui_label(r.x + 7, r.y + (r.h - GFX_GLYPH_H) / 2, text, GUI_COLOR_TEXT);
    return gui_point_in(r, current.mouse_x, current.mouse_y) && current.mouse_pressed;
}

void gui_separator(int x, int y, int width) {
    gfx_hline(x, y, width, GUI_COLOR_BORDER);
}
