/* SPDX-License-Identifier: MIT */
#include "gfx.h"
#include "cyrillic_font.h"

static uint32_t backbuf[GFX_MAX_W * GFX_MAX_H];
static uint32_t screen_w, screen_h;
static uint32_t *drawbuf = backbuf;
static uint32_t draw_w, draw_h, draw_stride;

int gfx_init(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0 || width > GFX_MAX_W || height > GFX_MAX_H) return 0;
    screen_w = width;
    screen_h = height;
    drawbuf = backbuf;
    draw_w = width; draw_h = height; draw_stride = width;
    return 1;
}

uint32_t gfx_width(void)  { return screen_w; }
uint32_t gfx_height(void) { return screen_h; }

const uint32_t *gfx_backbuffer(void) { return backbuf; }
int gfx_target_begin(uint32_t *pixels,uint32_t width,uint32_t height,uint32_t stride) {
    if(!pixels||!width||!height||width>GFX_MAX_W||height>GFX_MAX_H||stride<width)return 0;
    drawbuf=pixels;draw_w=width;draw_h=height;draw_stride=stride;return 1;
}
void gfx_target_end(void) {
    drawbuf=backbuf;draw_w=screen_w;draw_h=screen_h;draw_stride=screen_w;
}

void gfx_pixel(int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || (uint32_t)x >= draw_w || (uint32_t)y >= draw_h) return;
    drawbuf[(uint32_t)y * draw_stride + (uint32_t)x] = color;
}

void gfx_fill(int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    long long x1 = (long long)x + w, y1 = (long long)y + h;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    if (x1 > (long long)draw_w) x1 = draw_w;
    if (y1 > (long long)draw_h) y1 = draw_h;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = drawbuf + (uint32_t)yy * draw_stride;
        for (int xx = x0; xx < x1; xx++) row[xx] = color;
    }
}

void gfx_hline(int x, int y, int len, uint32_t color) { gfx_fill(x, y, len, 1, color); }
void gfx_vline(int x, int y, int len, uint32_t color) { gfx_fill(x, y, 1, len, color); }

void gfx_present(volatile uint32_t *dst, uint32_t pitch_px) {
    for (uint32_t y = 0; y < screen_h; y++) {
        const uint32_t *src = backbuf + y * screen_w;
        volatile uint32_t *out = dst + y * pitch_px;
        for (uint32_t x = 0; x < screen_w; x++) out[x] = src[x];
    }
}

void gfx_present24(volatile uint8_t *dst, uint32_t pitch_bytes) {
    for (uint32_t y = 0; y < screen_h; y++) {
        const uint32_t *src = backbuf + y * screen_w;
        volatile uint8_t *out = dst + (uint64_t)y * pitch_bytes;
        for (uint32_t x = 0; x < screen_w; x++) {
            uint32_t c = src[x];
            out[0] = (uint8_t)c;
            out[1] = (uint8_t)(c >> 8);
            out[2] = (uint8_t)(c >> 16);
            out += 3;
        }
    }
}

/* ---- Font: 5x7, letters and digits as bitmaps (bit 4 = leftmost pixel) ---- */

static const uint8_t font_alnum[36][GFX_GLYPH_H] = {
    /* A-Z */
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    /* 0-9 */
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

/* Punctuation is described by a predicate on (row, col). Returns -1 if the
 * character is not a known punctuation mark. */
static int punct_pixel(char ch, int r, int c) {
    switch (ch) {
    case ' ':  return 0;
    case '.':  return r == 6 && c == 2;
    case ',':  return (r == 6 && c == 2) || (r == 7 && c == 1);
    case ':':  return c == 2 && (r == 2 || r == 5);
    case ';':  return (c == 2 && (r == 2 || r == 5)) || (r == 7 && c == 1);
    case '!':  return c == 2 && (r < 5 || r == 6);
    case '?':  return (r == 0 && c > 0 && c < 4) || (r == 1 && (c == 0 || c == 4)) ||
                      (r == 2 && c == 3) || (r == 3 && c == 2) || (r == 5 && c == 2);
    case '-':  return r == 3 && c > 0 && c < 4;
    case '_':  return r == 6;
    case '=':  return r == 2 || r == 4;
    case '/':  return r + c == 4;
    case '\\': return r == c;
    case '>':  return c == 4 - (r < 3 ? 3 - r : r - 3);   /* apex on the right */
    case '<':  return c == (r < 3 ? 3 - r : r - 3);       /* apex on the left */
    case '[':
    case ']':  return c == 0 || c == 4 || r == 0 || r == 6;
    case '(':  return (c == 1 && (r == 0 || r == 6)) || (c == 0 && r > 0 && r < 6);
    case ')':  return (c == 3 && (r == 0 || r == 6)) || (c == 4 && r > 0 && r < 6);
    case '|':  return c == 2;
    case '#':  return c == 1 || c == 3 || r == 2 || r == 4;
    case '*':  return r == 3 || c == 2 || (r == 1 && c == 1) || (r == 5 && c == 3);
    case '+':  return r == 3 || c == 2;
    case '\'': return r < 2 && c == 2;
    case '"':  return r < 2 && (c == 1 || c == 3);
    case '@':  return r == 0 || r == 6 || c == 0 || c == 4 || (r == 3 && c == 3);
    default:   return -1;
    }
}

static void glyph_mode(int x, int y, char ch, uint32_t fg, uint32_t bg, int transparent) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');

    int idx = -1;
    if (ch >= 'A' && ch <= 'Z') idx = ch - 'A';
    else if (ch >= '0' && ch <= '9') idx = 26 + ch - '0';

    if (idx >= 0) {
        for (int r = 0; r < GFX_GLYPH_H; r++)
            for (int c = 0; c < GFX_GLYPH_W; c++)
                if (font_alnum[idx][r] & (1 << (4 - c))) gfx_pixel(x + c, y + r, fg);
                else if (!transparent) gfx_pixel(x + c, y + r, bg);
        return;
    }

    int known = punct_pixel(ch, 0, 0) >= 0;
    for (int r = 0; r < GFX_GLYPH_H; r++) {
        for (int c = 0; c < GFX_GLYPH_W; c++) {
            int on;
            if (known) on = punct_pixel(ch, r, c);
            else on = (r == 0 || r == GFX_GLYPH_H - 1 || c == 0 || c == GFX_GLYPH_W - 1); /* unknown: box */
            if (on) gfx_pixel(x + c, y + r, fg);
            else if (!transparent) gfx_pixel(x + c, y + r, bg);
        }
    }
    /* Descenders of ',' and ';' live on an eighth row. */
    if (ch == ',' || ch == ';') {
        for (int c = 0; c < GFX_GLYPH_W; c++)
            if (punct_pixel(ch, GFX_GLYPH_H, c)) gfx_pixel(x + c, y + GFX_GLYPH_H, fg);
            else if (!transparent) gfx_pixel(x + c, y + GFX_GLYPH_H, bg);
    }
}

/* Decode one UTF-8 code point. Invalid sequences become '?'. */
static uint32_t utf8_next(const unsigned char **p) {
    const unsigned char *s = *p;
    uint32_t cp;
    if (s[0] < 0x80u) { *p = s + 1; return s[0]; }
    if ((s[0] & 0xE0u) == 0xC0u && s[1] && (s[1] & 0xC0u) == 0x80u) {
        cp = ((uint32_t)(s[0] & 0x1Fu) << 6) | (s[1] & 0x3Fu);
        if (cp >= 0x80u) { *p = s + 2; return cp; }
    } else if ((s[0] & 0xF0u) == 0xE0u && s[1] && s[2] &&
               (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u) {
        cp = ((uint32_t)(s[0] & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) |
             (s[2] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) { *p = s + 3; return cp; }
    }
    *p = s + 1;
    return '?';
}

static void cyrillic_glyph(int x, int y, uint32_t cp, uint32_t fg, uint32_t bg, int transparent) {
    const uint8_t *rows = cyrillic_font[cp - 0x400u];
    for (int r = 0; r < 12; ++r) {
        for (int c = 0; c < 8; ++c) {
            if (rows[r] & (uint8_t)(0x80u >> c)) gfx_pixel(x + c, y + r, fg);
            else if (!transparent) gfx_pixel(x + c, y + r, bg);
        }
    }
}

static int text_draw(int x, int y, const char *s, uint32_t fg, uint32_t bg, int transparent) {
    const unsigned char *p = (const unsigned char *)s;
    int start = x;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        if (cp >= 0x400u && cp <= 0x4FFu) {
            cyrillic_glyph(x, y, cp, fg, bg, transparent);
            x += 9;
        } else {
            glyph_mode(x, y, (char)(cp <= 0x7Fu ? cp : '?'), fg, bg, transparent);
            x += GFX_ADVANCE;
        }
    }
    return x - start;
}

int gfx_text_width(const char *s) {
    int width = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        width += (cp >= 0x400u && cp <= 0x4FFu) ? 9 : GFX_ADVANCE;
    }
    return width;
}

void gfx_text(int x, int y, const char *s, uint32_t fg, uint32_t bg) {
    (void)text_draw(x, y, s, fg, bg, 0);
}

void gfx_text_overlay(int x, int y, const char *s, uint32_t fg) {
    (void)text_draw(x, y, s, fg, 0, 1);
}
