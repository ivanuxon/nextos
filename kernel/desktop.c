/* SPDX-License-Identifier: MIT */
#include "desktop.h"
#include "app.h"
#include "nap_apps.h"
#include "wallpaper_data.h"
#include <stddef.h>

#define BG       0x00101B2Bu
#define BG2      0x00172439u
#define PANEL    0x00132033u
#define PANEL2   0x00243752u
#define ACCENT   0x003478F6u
#define CYAN     0x0069D5E8u
#define TEXT     0x00F1F5FCu
#define MUTED    0x00B8C7DCu
#define BLACK    0x00081018u
#define LINE     0x00324862u
#define LINEH    12

static int H(void) { return (int)gfx_height(); }
static int W(void) { return (int)gfx_width(); }

static int ww(void) {
    int w = W() - 24;
    return w < 400 ? w : (w > 590 ? 590 : w);
}

static int wh(void) {
    int h = H() - DESKTOP_TASKBAR_H - 24;
    return h < 300 ? h : (h > 430 ? 430 : h);
}

struct rect desktop_start_button_rect(void) {
    return (struct rect){ 10, H() - 32, 76, 26 };
}

struct rect desktop_taskbar_button_rect(void) {
    return (struct rect){ 94, H() - 32, 118, 26 };
}

static struct rect taskbar_app_rect(void) {
    return (struct rect){ 220, H() - 32, 126, 26 };
}

static struct rect taskbar_quick_calc_rect(void) {
    return (struct rect){ 354, H() - 32, 68, 26 };
}

static struct rect taskbar_quick_notes_rect(void) {
    return (struct rect){ 428, H() - 32, 74, 26 };
}

struct rect desktop_window_rect(const struct desktop *d) {
    return (struct rect){ d->win_x, d->win_y, ww(), wh() };
}

struct rect desktop_title_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + 12, d->win_y + 8, ww() - 24, 28 };
}

struct rect desktop_minimize_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + ww() - 50, d->win_y + 11, 16, 16 };
}

struct rect desktop_close_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + ww() - 28, d->win_y + 11, 16, 16 };
}

struct rect desktop_menu_rect(void) {
    return (struct rect){ 10, H() - 256, 236, 220 };
}

struct rect desktop_menu_item_rect(enum menu_item i) {
    return (struct rect){ 22, H() - 248 + ((int)i * 36), 212, 32 };
}

struct rect desktop_icon_rect(enum desktop_icon i) {
    int iw = W() < 960 ? 126 : 146;
    return (struct rect){ W() - iw - 12, 24 + (int)i * 72, iw, 56 };
}

static struct rect termrect(const struct desktop *d) {
    return (struct rect){ d->win_x + 12, d->win_y + 54, ww() - 24, wh() - 92 };
}

static void clamp(struct desktop *d) {
    int mx = W() - ww();
    int my = H() - DESKTOP_TASKBAR_H - wh();
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    if (d->win_x > mx) d->win_x = mx;
    if (d->win_y > my) d->win_y = my;
    if (d->win_x < 0) d->win_x = 0;
    if (d->win_y < 0) d->win_y = 0;
}

void desktop_init(struct desktop *d) {
    d->win_x = (W() - ww()) / 2;
    d->win_y = (H() - wh()) / 2;
    d->window_open = 1;
    d->start_open = 0;
    d->task_manager_open = 0;
    d->mouse_x = W() / 2;
    d->mouse_y = H() / 2;
    d->mouse_left = d->dragging = 0;
    d->drag_dx = d->drag_dy = 0;
    d->ticks = 0;
    clamp(d);
}

static enum shell_action activate(struct desktop *d, struct shell *sh, enum menu_item i) {
    d->start_open = 0;
    switch (i) {
    case MENU_TERMINAL:
        nextos_app_stop();
        d->window_open = 1;
        d->task_manager_open = 0;
        break;
    case MENU_MY_COMPUTER:
        nextos_app_stop();
        shell_print(sh, "File Manager: use LS, CD, CAT, TOUCH, MKDIR, WRITE, RM and TREE.");
        d->window_open = 1;
        break;
    case MENU_NAP_PACKAGES:
        d->task_manager_open = 0;
        (void)nextos_app_launch("napmgr");
        break;
    case MENU_TASK_MANAGER:
        nextos_app_stop();
        d->task_manager_open = 1;
        d->window_open = 0;
        break;
    case MENU_SHUTDOWN:
        return SHELL_ACTION_POWEROFF;
    default:
        break;
    }
    return SHELL_ACTION_NONE;
}

static enum shell_action click(struct desktop *d, struct shell *sh, int x, int y) {
    if (d->start_open) {
        if (rect_contains(desktop_menu_rect(), x, y)) {
            for (int i = 0; i < MENU_ITEM_COUNT; i++) {
                if (rect_contains(desktop_menu_item_rect((enum menu_item)i), x, y)) {
                    return activate(d, sh, (enum menu_item)i);
                }
            }
            return SHELL_ACTION_NONE;
        }
        d->start_open = 0;
    } else if (rect_contains(desktop_start_button_rect(), x, y)) {
        d->start_open = 1;
        return SHELL_ACTION_NONE;
    }

    if (rect_contains(desktop_taskbar_button_rect(), x, y)) {
        nextos_app_stop();
        d->window_open = 1;
        d->task_manager_open = 0;
        return SHELL_ACTION_NONE;
    }
    if (rect_contains(taskbar_quick_calc_rect(), x, y)) {
        d->task_manager_open = 0;
        (void)nextos_app_launch("calc");
        return SHELL_ACTION_NONE;
    }
    if (rect_contains(taskbar_quick_notes_rect(), x, y)) {
        d->task_manager_open = 0;
        (void)nextos_app_launch("notes");
        return SHELL_ACTION_NONE;
    }
    if (nextos_app_active() && rect_contains(taskbar_app_rect(), x, y)) {
        return SHELL_ACTION_NONE;
    }

    if (d->task_manager_open) {
        struct rect r = { W() / 2 - 210, H() / 2 - 150, 420, 300 };
        if (rect_contains((struct rect){ r.x + r.w - 34, r.y + 8, 22, 22 }, x, y)) {
            d->task_manager_open = 0;
        }
        return SHELL_ACTION_NONE;
    }
    if (nextos_app_active()) {
        (void)nap_apps_handle_mouse(x, y, 1, 1, 0);
        return SHELL_ACTION_NONE;
    }
    if (d->window_open) {
        if (rect_contains(desktop_close_rect(d), x, y) || rect_contains(desktop_minimize_rect(d), x, y)) {
            d->window_open = 0;
            return SHELL_ACTION_NONE;
        }
        if (rect_contains(desktop_title_rect(d), x, y)) {
            d->dragging = 1;
            d->drag_dx = x - d->win_x;
            d->drag_dy = y - d->win_y;
            return SHELL_ACTION_NONE;
        }
        if (rect_contains(desktop_window_rect(d), x, y)) {
            return SHELL_ACTION_NONE;
        }
    }
    for (int i = 0; i < ICON_COUNT; i++) {
        if (rect_contains(desktop_icon_rect((enum desktop_icon)i), x, y)) {
            if (i == ICON_TASK_MANAGER) {
                nextos_app_stop();
                d->task_manager_open = 1;
                d->window_open = 0;
            } else if (i == ICON_CALCULATOR) {
                d->task_manager_open = 0;
                (void)nextos_app_launch("calc");
            } else if (i == ICON_NOTES) {
                d->task_manager_open = 0;
                (void)nextos_app_launch("notes");
            } else if (i == ICON_NAP_PACKAGES) {
                d->task_manager_open = 0;
                (void)nextos_app_launch("napmgr");
            } else {
                nextos_app_stop();
                d->task_manager_open = 0;
                d->window_open = 1;
                shell_print(sh, "File Manager: VFS browser entry selected. Use LS / TREE.");
            }
            return SHELL_ACTION_NONE;
        }
    }
    return SHELL_ACTION_NONE;
}

enum shell_action desktop_mouse(struct desktop *d, struct shell *sh, const struct mouse_event *ev) {
    d->mouse_x += ev->dx;
    d->mouse_y += ev->dy;
    if (d->mouse_x < 0) d->mouse_x = 0;
    if (d->mouse_y < 0) d->mouse_y = 0;
    if (d->mouse_x >= W()) d->mouse_x = W() - 1;
    if (d->mouse_y >= H()) d->mouse_y = H() - 1;
    int was = d->mouse_left;
    d->mouse_left = ev->left;
    int pressed = (d->mouse_left && !was) ? 1 : 0;
    int released = (!d->mouse_left && was) ? 1 : 0;

    if (nextos_app_active() && d->mouse_y < H() - DESKTOP_TASKBAR_H &&
        !(d->start_open && rect_contains(desktop_menu_rect(), d->mouse_x, d->mouse_y))) {
        (void)nap_apps_handle_mouse(d->mouse_x, d->mouse_y, d->mouse_left, pressed, released);
    }

    enum shell_action a = SHELL_ACTION_NONE;
    if (pressed) a = click(d, sh, d->mouse_x, d->mouse_y);
    if (!d->mouse_left) d->dragging = 0;
    if (d->dragging) {
        d->win_x = d->mouse_x - d->drag_dx;
        d->win_y = d->mouse_y - d->drag_dy;
        clamp(d);
    }
    return a;
}

static void draw_wallpaper(void) {
    int sw = W();
    int sh = H() - DESKTOP_TASKBAR_H;
    if (sw <= 0 || sh <= 0) return;
    for (int y = 0; y < sh; ++y) {
        int wy = (y * WALLPAPER_H) / sh;
        if (wy >= WALLPAPER_H) wy = WALLPAPER_H - 1;
        const uint32_t *row = wallpaper_pixels + wy * WALLPAPER_W;
        for (int x = 0; x < sw; ++x) {
            int wx = (x * WALLPAPER_W) / sw;
            if (wx >= WALLPAPER_W) wx = WALLPAPER_W - 1;
            gfx_pixel(x, y, row[wx]);
        }
    }
}

static void draw_glyph_icon(int x, int y, int i) {
    if (i == ICON_MY_COMPUTER) {
        gfx_fill(x + 3, y + 6, 11, 4, 0x00F6C453u);
        gfx_fill(x + 3, y + 9, 25, 18, 0x00F2B238u);
        gfx_fill(x + 5, y + 12, 21, 13, 0x00FFD875u);
    } else if (i == ICON_NAP_PACKAGES) {
        gfx_fill(x + 4, y + 6, 23, 21, 0x003B82F6u);
        gfx_fill(x + 4, y + 14, 23, 3, 0x0093C5FDu);
        gfx_fill(x + 14, y + 6, 4, 21, 0x0093C5FDu);
    } else if (i == ICON_TASK_MANAGER) {
        gfx_fill(x + 3, y + 6, 25, 20, 0x000F172Au);
        gfx_hline(x + 5, y + 18, 5, CYAN);
        gfx_vline(x + 10, y + 11, 8, CYAN);
        gfx_vline(x + 14, y + 11, 11, CYAN);
        gfx_hline(x + 10, y + 11, 4, CYAN);
        gfx_hline(x + 15, y + 16, 11, CYAN);
    } else if (i == ICON_CALCULATOR) {
        gfx_fill(x + 5, y + 4, 21, 25, 0x007C3AEDu);
        gfx_fill(x + 8, y + 7, 15, 5, 0x00DDD6FEu);
        for (int r = 0; r < 2; ++r) {
            for (int c = 0; c < 3; ++c) {
                gfx_fill(x + 8 + c * 5, y + 15 + r * 6, 4, 4, TEXT);
            }
        }
    } else {
        gfx_fill(x + 5, y + 4, 21, 25, 0x00F8FAFCu);
        gfx_fill(x + 5, y + 4, 21, 5, 0x00F59E0Bu);
        gfx_hline(x + 8, y + 13, 14, 0x00475569u);
        gfx_hline(x + 8, y + 18, 14, 0x00475569u);
        gfx_hline(x + 8, y + 23, 9, 0x00475569u);
    }
}

static void draw_clipped_label(int x, int y, int max_w, const char *s, uint32_t fg) {
    char buf[24];
    int max_chars = max_w / GFX_ADVANCE;
    if (max_chars < 1) return;
    if (max_chars >= (int)sizeof buf) max_chars = (int)sizeof buf - 1;
    int n = 0;
    while (n < max_chars && s[n]) {
        buf[n] = s[n];
        ++n;
    }
    buf[n] = 0;
    gfx_text_overlay(x, y, buf, fg);
}

static void iconart(struct rect r, int i, int hover) {
    uint32_t card = hover ? PANEL2 : PANEL;
    gfx_fill(r.x, r.y, r.w, r.h, card);
    gfx_hline(r.x, r.y, r.w, LINE);
    gfx_hline(r.x, r.y + r.h - 1, r.w, LINE);
    gfx_vline(r.x, r.y, r.h, LINE);
    gfx_vline(r.x + r.w - 1, r.y, r.h, LINE);

    draw_glyph_icon(r.x + 5, r.y + 11, i);

    const char *t1 = i == ICON_MY_COMPUTER ? "FILES"
                   : i == ICON_NAP_PACKAGES ? "NAP"
                   : i == ICON_TASK_MANAGER ? "SYSTEM"
                   : i == ICON_CALCULATOR ? "CALC"
                   : "NOTES";
    const char *t2 = i == ICON_MY_COMPUTER ? "BROWSER"
                   : i == ICON_NAP_PACKAGES ? "PKGS"
                   : i == ICON_TASK_MANAGER ? "MONITOR"
                   : i == ICON_CALCULATOR ? "APP"
                   : "EDITOR";

    int tx = r.x + 38;
    int max_tw = r.w - 42;
    draw_clipped_label(tx, r.y + 14, max_tw, t1, TEXT);
    draw_clipped_label(tx, r.y + 28, max_tw, t2, MUTED);
}

static void draw_terminal(const struct desktop *d, const struct shell *sh) {
    struct rect w = desktop_window_rect(d), t = termrect(d);
    gfx_fill(w.x, w.y, w.w, w.h, PANEL);
    gfx_fill(w.x, w.y, w.w, 42, BG2);
    gfx_fill(w.x + 12, w.y + 12, 12, 12, ACCENT);
    gfx_text(w.x + 34, w.y + 15, "NEXTOS TERMINAL", TEXT, BG2);
    gfx_fill(w.x + w.w - 30, w.y + 12, 16, 16, 0x00D85C6Au);
    gfx_text(w.x + w.w - 26, w.y + 16, "X", TEXT, 0x00D85C6Au);
    gfx_text(w.x + 14, w.y + 44, "SHELL  /  VFS  /  NAP", MUTED, PANEL);
    gfx_fill(t.x, t.y, t.w, t.h, BLACK);
    int rows = (t.h - 12) / LINEH;
    if (rows < 2) rows = 2;
    unsigned count = shell_log_count(sh);
    unsigned visible = count > (unsigned)(rows - 1) ? (unsigned)(rows - 1) : count;
    unsigned first = count - visible;
    int tx = t.x + 8, ty = t.y + 8;
    for (unsigned i = 0; i < visible; i++) {
        gfx_text(tx, ty + (int)i * LINEH, shell_log_line(sh, first + i), CYAN, BLACK);
    }
    char prompt[sizeof SHELL_PROMPT + SHELL_INPUT_MAX];
    size_t n = 0;
    for (const char *p = SHELL_PROMPT; *p; p++) prompt[n++] = *p;
    for (unsigned i = 0; i < sh->input_len; i++) prompt[n++] = sh->input[i];
    prompt[n] = 0;
    int py = ty + (int)visible * LINEH;
    gfx_text(tx, py, prompt, TEXT, BLACK);
    gfx_fill(tx + (int)n * GFX_ADVANCE, py, 5, 7, TEXT);
    gfx_fill(w.x + 12, w.y + w.h - 30, w.w - 24, 18, BG2);
    gfx_text(w.x + 20, w.y + w.h - 25, "TERMINAL  |  READY", MUTED, BG2);
}

static void draw_taskmgr(const struct desktop *d, const struct shell *sh) {
    int x = W() / 2 - 210, y = H() / 2 - 150;
    gfx_fill(x, y, 420, 300, PANEL);
    gfx_fill(x, y, 420, 42, BG2);
    gfx_fill(x + 14, y + 14, 12, 12, CYAN);
    gfx_text(x + 36, y + 15, "SYSTEM MONITOR", TEXT, BG2);
    gfx_fill(x + 386, y + 10, 22, 22, 0x00D85C6Au);
    gfx_text(x + 393, y + 16, "X", TEXT, 0x00D85C6Au);
    gfx_text(x + 18, y + 58, "LIVE KERNEL / DISPLAY METRICS", CYAN, PANEL);
    gfx_text(x + 18, y + 84, "FRAMEBUFFER", MUTED, PANEL);
    unsigned w = gfx_width(), h = gfx_height();
    char nums[24];
    int p = 0;
    do { nums[p++] = (char)('0' + w % 10); w /= 10; } while (w && p < 10);
    char res[32];
    int k = 0;
    while (p) res[k++] = nums[--p];
    res[k++] = 'X';
    p = 0;
    do { nums[p++] = (char)('0' + h % 10); h /= 10; } while (h && p < 10);
    while (p) res[k++] = nums[--p];
    res[k] = 0;
    gfx_text(x + 18, y + 102, res, TEXT, PANEL);
    gfx_text(x + 18, y + 130, "CURSOR POSITION", MUTED, PANEL);
    p = 0;
    unsigned mx = (unsigned)d->mouse_x, my = (unsigned)d->mouse_y;
    do { nums[p++] = (char)('0' + mx % 10); mx /= 10; } while (mx && p < 10);
    k = 0;
    while (p) res[k++] = nums[--p];
    res[k++] = ' '; res[k++] = '/'; res[k++] = ' ';
    p = 0;
    do { nums[p++] = (char)('0' + my % 10); my /= 10; } while (my && p < 10);
    while (p) res[k++] = nums[--p];
    res[k] = 0;
    gfx_text(x + 18, y + 148, res, TEXT, PANEL);
    gfx_text(x + 18, y + 176, "SHELL BUFFER", MUTED, PANEL);
    gfx_text(x + 18, y + 194, "64 LOG SLOTS", TEXT, PANEL);
    gfx_text(x + 18, y + 222, "MEMORY: NOT TRACKED (NO ALLOCATOR)", 0x00F2BD65u, PANEL);
    gfx_text(x + 18, y + 246, "CPU: NO TIMER/SCHEDULER METRICS", 0x00F2BD65u, PANEL);
    gfx_text(x + 18, y + 270, "KERNEL: FREESTANDING X86_64", MUTED, PANEL);
    (void)sh;
}

static void menu_draw(const struct desktop *d) {
    struct rect m = desktop_menu_rect();
    gfx_fill(m.x, m.y, m.w, m.h, PANEL);
    gfx_fill(m.x, m.y, m.w, 38, BG2);
    gfx_text(m.x + 12, m.y + 14, "NEXTOS", TEXT, BG2);
    const char *labels[] = { "TERMINAL", "FILE MANAGER", "NAP CENTER", "TASK MANAGER", "POWER OFF" };
    for (int i = 0; i < MENU_ITEM_COUNT; i++) {
        struct rect r = desktop_menu_item_rect((enum menu_item)i);
        uint32_t bg = rect_contains(r, d->mouse_x, d->mouse_y) ? PANEL2 : PANEL;
        gfx_fill(r.x, r.y, r.w, r.h, bg);
        gfx_text(r.x + 12, r.y + 12, labels[i], TEXT, bg);
    }
}

static void cursor_draw(const struct desktop *d) {
    gfx_fill(d->mouse_x, d->mouse_y, 2, 12, TEXT);
    gfx_fill(d->mouse_x, d->mouse_y, 8, 2, TEXT);
    gfx_fill(d->mouse_x + 2, d->mouse_y + 2, 2, 7, TEXT);
}

static void draw_taskbar_btn(struct rect r, const char *label, int active, int hover) {
    uint32_t bg = active ? ACCENT : (hover ? PANEL2 : BG2);
    gfx_fill(r.x, r.y, r.w, r.h, bg);
    gfx_hline(r.x, r.y, r.w, active ? CYAN : LINE);
    gfx_hline(r.x, r.y + r.h - 1, r.w, LINE);
    gfx_vline(r.x, r.y, r.h, LINE);
    gfx_vline(r.x + r.w - 1, r.y, r.h, LINE);
    int tx = r.x + (r.w - (int)__builtin_strlen(label) * GFX_ADVANCE) / 2;
    int ty = r.y + (r.h - GFX_GLYPH_H) / 2;
    gfx_text_overlay(tx, ty, label, TEXT);
}

void desktop_draw(const struct desktop *d, const struct shell *sh) {
    draw_wallpaper();

    for (int i = 0; i < ICON_COUNT; i++) {
        struct rect ir = desktop_icon_rect((enum desktop_icon)i);
        iconart(ir, i, rect_contains(ir, d->mouse_x, d->mouse_y));
    }

    const struct nextos_app *active_app = nextos_app_active();
    if (active_app) {
        nap_apps_draw_active();
    } else {
        if (d->window_open) draw_terminal(d, sh);
        if (d->task_manager_open) draw_taskmgr(d, sh);
    }

    int ty = H() - DESKTOP_TASKBAR_H;
    gfx_fill(0, ty, W(), DESKTOP_TASKBAR_H, PANEL);
    gfx_hline(0, ty, W(), LINE);

    struct rect r_menu = desktop_start_button_rect();
    struct rect r_term = desktop_taskbar_button_rect();
    struct rect r_app  = taskbar_app_rect();
    struct rect r_qc   = taskbar_quick_calc_rect();
    struct rect r_qn   = taskbar_quick_notes_rect();

    draw_taskbar_btn(r_menu, "MENU", d->start_open, rect_contains(r_menu, d->mouse_x, d->mouse_y));
    draw_taskbar_btn(r_term, "TERMINAL", (!active_app && d->window_open), rect_contains(r_term, d->mouse_x, d->mouse_y));

    if (active_app) {
        draw_taskbar_btn(r_app, active_app->id, 1, rect_contains(r_app, d->mouse_x, d->mouse_y));
    } else if (d->task_manager_open) {
        draw_taskbar_btn(r_app, "SYSTEM", 1, rect_contains(r_app, d->mouse_x, d->mouse_y));
    }

    draw_taskbar_btn(r_qc, "CALC", 0, rect_contains(r_qc, d->mouse_x, d->mouse_y));
    draw_taskbar_btn(r_qn, "NOTES", 0, rect_contains(r_qn, d->mouse_x, d->mouse_y));

    gfx_text_overlay(W() - 96, ty + 14, "NEXTOS X64", CYAN);

    if (d->start_open) menu_draw(d);
    cursor_draw(d);
}
