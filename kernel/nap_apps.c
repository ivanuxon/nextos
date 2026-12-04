/* SPDX-License-Identifier: MIT */
#include "nap_apps.h"
#include "gui.h"
#include "nap.h"
#include "vfs.h"
#include <stddef.h>
#include <stdint.h>

static struct shell *bound_shell;
static int cur_mx, cur_my;
static int prev_left;

/* ---- helpers (freestanding, no libc) ---- */

static void copy_str(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        while (src[i] && i + 1 < cap) {
            dst[i] = src[i];
            ++i;
        }
    }
    dst[i] = 0;
}

static size_t str_len(const char *s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) ++n;
    return n;
}

static void format_i64(long long v, char *buf, size_t cap) {
    if (!buf || cap < 2) return;
    char tmp[32];
    int neg = 0;
    unsigned long long uv;
    if (v < 0) {
        neg = 1;
        uv = (unsigned long long)(-(v + 1)) + 1ull;
    } else {
        uv = (unsigned long long)v;
    }
    int p = 0;
    do {
        tmp[p++] = (char)('0' + (uv % 10ull));
        uv /= 10ull;
    } while (uv > 0 && p < 30);

    size_t o = 0;
    if (neg && o + 1 < cap) buf[o++] = '-';
    while (p > 0 && o + 1 < cap) buf[o++] = tmp[--p];
    buf[o] = 0;
}

static int parse_i64(const char *s, long long *out) {
    if (!s || !out) return 0;
    while (*s == ' ') ++s;
    if (!*s) return 0;
    int neg = 0;
    if (*s == '-') { neg = 1; ++s; }
    else if (*s == '+') { ++s; }
    if (!*s) return 0;
    long long acc = 0;
    while (*s >= '0' && *s <= '9') {
        acc = acc * 10ll + (*s - '0');
        ++s;
    }
    while (*s == ' ') ++s;
    if (*s != 0) return 0;
    *out = neg ? -acc : acc;
    return 1;
}

static int draw_close_button(struct rect win) {
    struct rect close_btn = { win.x + win.w - 24, win.y + 5, 18, 17 };
    gfx_fill(close_btn.x, close_btn.y, close_btn.w, close_btn.h, 0xD85C6Au);
    gui_label(close_btn.x + 6, close_btn.y + 5, "X", GUI_COLOR_TEXT);
    return gui_point_in(close_btn, cur_mx, cur_my) && prev_left;
}

/* ============================================================================
 * 1. NAP Calculator ("calc")
 * ============================================================================ */

#define CALC_EXPR_MAX 31

static char calc_expr[CALC_EXPR_MAX + 1];
static char calc_res[32];

static void calc_eval(void) {
    char op = 0;
    const char *p = calc_expr;
    while (*p == ' ') ++p;
    if (*p == '-' || *p == '+') ++p;
    while (*p >= '0' && *p <= '9') ++p;
    while (*p == ' ') ++p;
    if (*p == '+' || *p == '-' || *p == '*' || *p == '/') {
        op = *p;
    }
    if (!op) {
        long long v = 0;
        if (parse_i64(calc_expr, &v)) format_i64(v, calc_res, sizeof calc_res);
        else copy_str(calc_res, sizeof calc_res, "ERR");
        return;
    }

    char left_s[24], right_s[24];
    size_t l_len = (size_t)(p - calc_expr);
    if (l_len >= sizeof left_s) l_len = sizeof left_s - 1;
    copy_str(left_s, l_len + 1, calc_expr);
    copy_str(right_s, sizeof right_s, p + 1);

    long long a = 0, b = 0;
    if (!parse_i64(left_s, &a) || !parse_i64(right_s, &b)) {
        copy_str(calc_res, sizeof calc_res, "ERR");
        return;
    }

    long long r = 0;
    if (op == '+') r = a + b;
    else if (op == '-') r = a - b;
    else if (op == '*') r = a * b;
    else if (op == '/') {
        if (b == 0) { copy_str(calc_res, sizeof calc_res, "DIV0"); return; }
        r = a / b;
    }
    format_i64(r, calc_res, sizeof calc_res);
}

static void calc_append_ch(char ch) {
    size_t n = str_len(calc_expr);
    if (n < CALC_EXPR_MAX) {
        calc_expr[n] = ch;
        calc_expr[n + 1] = 0;
    }
}

static void calc_start(void) {
    copy_str(calc_expr, sizeof calc_expr, "12+30");
    calc_eval();
}

static void calc_stop(void) { }

static void calc_event(const struct nextos_app_event *ev) {
    if (!ev) return;
    if (ev->type == NEXTOS_APP_EVENT_KEY) {
        int k = ev->key;
        if (k == '\n' || k == '\r' || k == '=') {
            calc_eval();
        } else if (k == '\b') {
            size_t n = str_len(calc_expr);
            if (n > 0) calc_expr[n - 1] = 0;
        } else if (k == 'c' || k == 'C') {
            calc_expr[0] = 0;
            copy_str(calc_res, sizeof calc_res, "0");
        } else if ((k >= '0' && k <= '9') || k == '+' || k == '-' || k == '*' || k == '/') {
            calc_append_ch((char)k);
        }
    }
}

static void calc_draw(void) {
    int sw = (int)gfx_width();
    int sh = (int)gfx_height();
    struct rect win = { sw / 2 - 140, sh / 2 - 135, 280, 240 };
    gui_window(win, "NAP CALCULATOR");
    if (draw_close_button(win)) {
        nextos_app_stop();
        return;
    }

    struct rect disp = { win.x + 14, win.y + 36, win.w - 28, 26 };
    gui_text_field(disp, calc_expr[0] ? calc_expr : "0", 1);

    char out_line[48] = "= ";
    copy_str(out_line + 2, sizeof out_line - 2, calc_res);
    gui_label(win.x + 16, win.y + 68, out_line, GUI_COLOR_ACCENT);

    static const char *labels[16] = {
        "7", "8", "9", "/",
        "4", "5", "6", "*",
        "1", "2", "3", "-",
        "C", "0", "=", "+"
    };

    int bw = 58, bh = 28, gap = 6;
    int gx = win.x + 14, gy = win.y + 88;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            int idx = r * 4 + c;
            struct rect br = { gx + c * (bw + gap), gy + r * (bh + gap), bw, bh };
            if (gui_button(br, labels[idx])) {
                const char *lb = labels[idx];
                if (lb[0] == 'C') {
                    calc_expr[0] = 0;
                    copy_str(calc_res, sizeof calc_res, "0");
                } else if (lb[0] == '=') {
                    calc_eval();
                } else {
                    calc_append_ch(lb[0]);
                }
            }
        }
    }
}

static const struct nextos_app nap_calc_app = {
    .abi_version = NEXTOS_APP_ABI_VERSION,
    .id = "calc",
    .name = "NAP Calculator",
    .start = calc_start,
    .stop = calc_stop,
    .event = calc_event,
    .draw = calc_draw
};

/* ============================================================================
 * 2. NAP Notes ("notes")
 * ============================================================================ */

#define NOTES_BUF_MAX 255
#define NOTES_PATH "/documents/Welcome.txt"

static char notes_buf[NOTES_BUF_MAX + 1];
static char notes_status[48];

static void notes_start(void) {
    const char *existing = vfs_read(NOTES_PATH);
    if (existing) {
        copy_str(notes_buf, sizeof notes_buf, existing);
        copy_str(notes_status, sizeof notes_status, "LOADED /DOCUMENTS/WELCOME.TXT");
    } else {
        copy_str(notes_buf, sizeof notes_buf, "HELLO FROM NAP NOTES");
        copy_str(notes_status, sizeof notes_status, "NEW BUFFER");
    }
}

static void notes_stop(void) { }

static void notes_save(void) {
    if (!vfs_isdir("/documents")) {
        (void)vfs_mkdir("/documents");
    }
    if (vfs_write(NOTES_PATH, notes_buf)) {
        copy_str(notes_status, sizeof notes_status, "SAVED TO VFS");
    } else {
        copy_str(notes_status, sizeof notes_status, "SAVE FAILED");
    }
}

static void notes_event(const struct nextos_app_event *ev) {
    if (!ev || ev->type != NEXTOS_APP_EVENT_KEY) return;
    int k = ev->key;
    if (k == '\b') {
        size_t n = str_len(notes_buf);
        if (n > 0) notes_buf[n - 1] = 0;
    } else if (k == '\n' || k == '\r') {
        notes_save();
    } else if (k >= 32 && k <= 126) {
        size_t n = str_len(notes_buf);
        if (n < NOTES_BUF_MAX) {
            notes_buf[n] = (char)k;
            notes_buf[n + 1] = 0;
        }
    }
}

static void draw_wrapped_text(struct rect area, const char *text) {
    gfx_fill(area.x, area.y, area.w, area.h, GUI_COLOR_FIELD);
    gfx_fill(area.x, area.y, area.w, 1, GUI_COLOR_ACCENT);
    gfx_fill(area.x, area.y + area.h - 1, area.w, 1, GUI_COLOR_ACCENT);
    gfx_fill(area.x, area.y, 1, area.h, GUI_COLOR_ACCENT);
    gfx_fill(area.x + area.w - 1, area.y, 1, area.h, GUI_COLOR_ACCENT);

    int cols = (area.w - 14) / GFX_ADVANCE;
    int max_rows = (area.h - 12) / 11;
    if (cols < 1) cols = 1;
    if (max_rows < 1) max_rows = 1;

    size_t pos = 0;
    size_t total = str_len(text);
    for (int row = 0; row < max_rows && pos < total; ++row) {
        char line[64];
        int take = cols;
        if (take >= (int)sizeof line) take = (int)sizeof line - 1;
        int n = 0;
        while (n < take && pos < total) {
            char ch = text[pos++];
            if (ch == '\n' || ch == '\r') break;
            line[n++] = ch;
        }
        line[n] = 0;
        gui_label(area.x + 7, area.y + 7 + row * 11, line, GUI_COLOR_TEXT);
    }
}

static void notes_draw(void) {
    int sw = (int)gfx_width();
    int sh = (int)gfx_height();
    struct rect win = { sw / 2 - 190, sh / 2 - 125, 380, 220 };
    gui_window(win, "NAP NOTES - WELCOME.TXT");
    if (draw_close_button(win)) {
        nextos_app_stop();
        return;
    }

    struct rect area = { win.x + 14, win.y + 38, win.w - 28, 96 };
    draw_wrapped_text(area, notes_buf);

    struct rect btn_save = { win.x + 14, win.y + 146, 100, 28 };
    struct rect btn_clr  = { win.x + 124, win.y + 146, 100, 28 };
    if (gui_button(btn_save, "SAVE VFS")) notes_save();
    if (gui_button(btn_clr, "CLEAR")) {
        notes_buf[0] = 0;
        copy_str(notes_status, sizeof notes_status, "CLEARED");
    }

    gui_label(win.x + 14, win.y + 186, notes_status, GUI_COLOR_MUTED);
}

static const struct nextos_app nap_notes_app = {
    .abi_version = NEXTOS_APP_ABI_VERSION,
    .id = "notes",
    .name = "NAP Notes",
    .start = notes_start,
    .stop = notes_stop,
    .event = notes_event,
    .draw = notes_draw
};

/* ============================================================================
 * 3. NAP Package Center ("napmgr")
 * ============================================================================ */

static struct nap_manifest demo_pkg;
static int demo_valid;
static char mgr_msg[64];

static void mgr_start(void) {
    demo_valid = (nap_parse_manifest(nap_demo_manifest(), &demo_pkg) == NAP_OK);
    copy_str(mgr_msg, sizeof mgr_msg, demo_valid ? "MANIFEST NAP1: VALID" : "MANIFEST ERROR");
}

static void mgr_stop(void) { }

static void mgr_event(const struct nextos_app_event *ev) {
    (void)ev;
}

static void mgr_draw(void) {
    int sw = (int)gfx_width();
    int sh = (int)gfx_height();
    struct rect win = { sw / 2 - 195, sh / 2 - 125, 390, 220 };
    gui_window(win, "NAP PACKAGE MANAGER");
    if (draw_close_button(win)) {
        nextos_app_stop();
        return;
    }

    if (demo_valid) {
        char line_name[64] = "PKG: ";
        char line_ver[64]  = "VER: ";
        char line_arch[64] = "ARCH: ";
        copy_str(line_name + 5, sizeof line_name - 5, demo_pkg.name);
        copy_str(line_ver + 5,  sizeof line_ver - 5,  demo_pkg.version);
        copy_str(line_arch + 6, sizeof line_arch - 6, demo_pkg.architecture);

        gui_label(win.x + 16, win.y + 42, line_name, GUI_COLOR_TEXT);
        gui_label(win.x + 16, win.y + 58, line_ver,  GUI_COLOR_TEXT);
        gui_label(win.x + 16, win.y + 74, line_arch, GUI_COLOR_MUTED);
        gui_label(win.x + 16, win.y + 92, demo_pkg.description, GUI_COLOR_MUTED);
    }

    struct rect btn_calc  = { win.x + 16,  win.y + 122, 110, 28 };
    struct rect btn_notes = { win.x + 136, win.y + 122, 110, 28 };
    struct rect btn_check = { win.x + 256, win.y + 122, 116, 28 };

    if (gui_button(btn_calc, "OPEN CALC")) {
        (void)nextos_app_launch("calc");
        return;
    }
    if (gui_button(btn_notes, "OPEN NOTES")) {
        (void)nextos_app_launch("notes");
        return;
    }
    if (gui_button(btn_check, "VALIDATE")) {
        demo_valid = (nap_parse_manifest(nap_demo_manifest(), &demo_pkg) == NAP_OK);
        copy_str(mgr_msg, sizeof mgr_msg, demo_valid ? "RE-VALIDATED: OK" : "INVALID MANIFEST");
        if (bound_shell) shell_print(bound_shell, "NAP Manager: manifest validated OK.");
    }

    gui_label(win.x + 16, win.y + 168, mgr_msg, GUI_COLOR_ACCENT);
}

static const struct nextos_app nap_mgr_app = {
    .abi_version = NEXTOS_APP_ABI_VERSION,
    .id = "napmgr",
    .name = "NAP Center",
    .start = mgr_start,
    .stop = mgr_stop,
    .event = mgr_event,
    .draw = mgr_draw
};

/* ============================================================================
 * Public API
 * ============================================================================ */

void nap_apps_init(void) {
    (void)nextos_app_register(&nap_calc_app);
    (void)nextos_app_register(&nap_notes_app);
    (void)nextos_app_register(&nap_mgr_app);
}

void nap_apps_bind_shell(struct shell *sh) {
    bound_shell = sh;
}

void nap_apps_draw_active(void) {
    if (!nextos_app_active()) return;
    struct gui_context ctx = {
        .mouse_x = cur_mx,
        .mouse_y = cur_my,
        .mouse_pressed = 0,
        .mouse_down = prev_left,
        .focused = 1
    };
    gui_begin(&ctx);
    nextos_app_draw();
    gui_end();
}

int nap_apps_handle_mouse(int x, int y, int left_down, int left_pressed, int left_released) {
    cur_mx = x;
    cur_my = y;
    prev_left = left_down;

    if (!nextos_app_active()) return 0;

    struct nextos_app_event ev;
    ev.x = x;
    ev.y = y;
    ev.key = 0;
    ev.buttons = (uint8_t)(left_down ? 1u : 0u);

    if (left_pressed) {
        ev.type = NEXTOS_APP_EVENT_MOUSE_DOWN;
        struct gui_context ctx = {
            .mouse_x = x,
            .mouse_y = y,
            .mouse_pressed = 1,
            .mouse_down = left_down,
            .focused = 1
        };
        gui_begin(&ctx);
        nextos_app_draw();
        gui_end();
        if (nextos_app_active()) {
            nextos_app_dispatch(&ev);
        }
        return 1;
    }
    if (left_released) {
        ev.type = NEXTOS_APP_EVENT_MOUSE_UP;
        nextos_app_dispatch(&ev);
        return 1;
    }
    ev.type = NEXTOS_APP_EVENT_MOUSE_MOVE;
    nextos_app_dispatch(&ev);
    return 1;
}

int nap_apps_handle_key(int key) {
    if (!nextos_app_active()) return 0;
    if (key == 0x1B) {
        nextos_app_stop();
        return 1;
    }
    struct nextos_app_event ev = {
        .type = NEXTOS_APP_EVENT_KEY,
        .x = cur_mx,
        .y = cur_my,
        .key = key,
        .buttons = (uint8_t)(prev_left ? 1u : 0u)
    };
    nextos_app_dispatch(&ev);
    return 1;
}
