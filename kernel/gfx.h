/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_GFX_H
#define NEXTOS_GFX_H

#include <stdint.h>

/*
 * Tiny software renderer. Everything is drawn into an off-screen back buffer
 * and copied to the real framebuffer in one go (gfx_present), which removes
 * the flicker of drawing straight into video memory.
 */

#define GFX_MAX_W 2560
#define GFX_MAX_H 1440

#define GFX_GLYPH_W   5
#define GFX_GLYPH_H   7
#define GFX_ADVANCE   7     /* horizontal distance between characters */

struct rect {
    int x, y, w, h;
};

static inline int rect_contains(struct rect r, int px, int py) {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

/* Select the screen size. Returns 0 if it does not fit the back buffer. */
int gfx_init(uint32_t width, uint32_t height);
uint32_t gfx_width(void);
uint32_t gfx_height(void);

void gfx_pixel(int x, int y, uint32_t color);
void gfx_fill(int x, int y, int w, int h, uint32_t color);
void gfx_hline(int x, int y, int len, uint32_t color);
void gfx_vline(int x, int y, int len, uint32_t color);
void gfx_text(int x, int y, const char *s, uint32_t fg, uint32_t bg);
/* Draw glyph foreground pixels only, preserving the pixels underneath. */
void gfx_text_overlay(int x, int y, const char *s, uint32_t fg);
/* Pixel width of a UTF-8 string using the active bitmap font. */
int gfx_text_width(const char *s);

/* Copy the back buffer to a 32-bit framebuffer with the given pitch (pixels). */
void gfx_present(volatile uint32_t *dst, uint32_t pitch_px);

/* Same, for a 24-bit (3 bytes per pixel) framebuffer; pitch is in bytes. */
void gfx_present24(volatile uint8_t *dst, uint32_t pitch_bytes);

/* Read-only view of the back buffer (width*height pixels, row-major). */
const uint32_t *gfx_backbuffer(void);

/* Redirect drawing primitives to a caller-owned off-screen surface.
 * gfx_width()/gfx_height() continue to report the physical display size.
 * The target dimensions bound writes; gfx_target_end() restores the display buffer. */
int gfx_target_begin(uint32_t *pixels, uint32_t width, uint32_t height, uint32_t stride);
void gfx_target_end(void);

#endif
