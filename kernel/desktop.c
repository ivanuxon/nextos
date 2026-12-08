/* SPDX-License-Identifier: MIT */
#include "desktop.h"
#include "app.h"
#include "nap_apps.h"
#include "wallpaper.h"
#include "lang.h"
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

static int ww(const struct desktop *d) {
    int max=W()-24; if(max<220)max=W();
    int w=d && d->win_w>0?d->win_w:(max>590?590:max);
    if (w > max) w = max;
    if (w < 220) w = max;
    return w;
}
static int wh(const struct desktop *d) {
    int max=H()-DESKTOP_TASKBAR_H-16; if(max<150)max=H()-DESKTOP_TASKBAR_H;
    int h=d && d->win_h>0?d->win_h:(max>430?430:max);
    if (h > max) h = max;
    if (h < 150) h = max;
    return h;
}

struct rect desktop_start_button_rect(void) {
    return (struct rect){ 6, H() - 32, W() < 500 ? 54 : 76, 26 };
}

struct rect desktop_taskbar_button_rect(void) {
    return (struct rect){ W() < 500 ? 66 : 94, H() - 32, W() < 500 ? 76 : 118, 26 };
}

static struct rect taskbar_app_rect(void) {
    return (struct rect){ W() < 500 ? 0 : 220, H() - 32, W() < 500 ? 0 : 126, 26 };
}

static struct rect taskbar_quick_calc_rect(void) {
    return (struct rect){ W() < 500 ? 146 : 354, H() - 32, W() < 500 ? 52 : 68, 26 };
}

static struct rect taskbar_quick_notes_rect(void) {
    return (struct rect){ W() < 500 ? 202 : 428, H() - 32, W() < 500 ? 58 : 74, 26 };
}

struct rect desktop_window_rect(const struct desktop *d) {
    return (struct rect){ d->win_x, d->win_y, ww(d), wh(d) };
}

struct rect desktop_title_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + 12, d->win_y + 8, ww(d) - 24, 28 };
}

struct rect desktop_minimize_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + ww(d) - 50, d->win_y + 11, 16, 16 };
}

struct rect desktop_close_rect(const struct desktop *d) {
    return (struct rect){ d->win_x + ww(d) - 28, d->win_y + 11, 16, 16 };
}

struct rect desktop_menu_rect(void) {
    int compact = H() < 320;
    int row_h = H() < 420 ? 20 : 26;
    int header_h = H() < 420 ? 24 : 34;
    int rows = compact ? (MENU_ITEM_COUNT + 1) / 2 : MENU_ITEM_COUNT;
    if (compact) row_h = 24;
    int height = header_h + rows * row_h + 8;
    int max_h = H() - DESKTOP_TASKBAR_H - 8;
    if (height > max_h) height = max_h;
    int width = W() < 320 ? W() - 16 : 252;
    if (compact && width < 280) width = W() - 16;
    return (struct rect){ 8, H() - DESKTOP_TASKBAR_H - height - 4, width, height };
}

struct rect desktop_menu_item_rect(enum menu_item i) {
    struct rect m = desktop_menu_rect();
    int compact = H() < 320;
    int header_h = H() < 420 ? 24 : 34;
    int rows = compact ? (MENU_ITEM_COUNT + 1) / 2 : MENU_ITEM_COUNT;
    int row_h = (m.h - header_h - 8) / rows;
    if (row_h < 16) row_h = 16;
    if (compact) {
        int col_w = (m.w - 24) / 2;
        int col = (int)i / rows;
        int row = (int)i % rows;
        return (struct rect){ m.x + 8 + col * (col_w + 8),
                              m.y + header_h + 2 + row * row_h,
                              col_w, row_h - 2 };
    }
    return (struct rect){ m.x + 8, m.y + header_h + 2 + (int)i * row_h,
                          m.w - 16, row_h - 2 };
}

struct rect desktop_icon_rect(enum desktop_icon i) {
    int iw = W() < 520 ? 126 : 146;
    int columns = W() >= 1200 ? 2 : 1;
    int rows = (H() - DESKTOP_TASKBAR_H - 42) / 64;
    if (rows < 1) rows = 1;
    if ((int)i >= rows * columns) return (struct rect){ -iw - 8, -80, iw, 56 };
    int col = (int)i / rows;
    int row = (int)i % rows;
    int x = W() - 12 - iw - col * (iw + 10);
    int y = 22 + row * 64;
    if (x < 4) x = 4;
    return (struct rect){ x, y, iw, 56 };
}

static struct rect termrect(const struct desktop *d) {
    return (struct rect){ d->win_x + 12, d->win_y + 54, ww(d) - 24, wh(d) - 92 };
}

static void clamp(struct desktop *d) {
    int mx = W() - ww(d);
    int my = H() - DESKTOP_TASKBAR_H - wh(d);
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    if (d->win_x > mx) d->win_x = mx;
    if (d->win_y > my) d->win_y = my;
    if (d->win_x < 0) d->win_x = 0;
    if (d->win_y < 0) d->win_y = 0;
}

void desktop_init(struct desktop *d) {
    d->win_w = W()-24; if(d->win_w>590)d->win_w=590;
    d->win_h = H()-DESKTOP_TASKBAR_H-24; if(d->win_h>430)d->win_h=430;
    d->win_x = (W() - ww(d)) / 2;
    d->win_y = (H() - wh(d)) / 2;
    d->window_open = 1;
    d->start_open = 0;
    d->task_manager_open = 0;
    d->mouse_x = W() / 2;
    d->mouse_y = H() / 2;
    d->mouse_left = d->dragging = 0;
    d->drag_dx = d->drag_dy = 0;
    d->app_dragging = d->app_resizing = 0;
    d->app_last_x = d->app_last_y = 0;
    d->resizing = d->resize_last_x = d->resize_last_y = 0;
    d->ticks = 0;
    clamp(d);
}

static enum shell_action activate(struct desktop *d, struct shell *sh, enum menu_item i) {
    (void)sh;
    d->start_open = 0;
    switch (i) {
    case MENU_TERMINAL:
        nextos_app_stop();
        d->window_open = 1;
        d->task_manager_open = 0;
        break;
    case MENU_MY_COMPUTER:
        d->task_manager_open = 0;
        (void)nextos_app_launch("files");
        break;
    case MENU_NAP_PACKAGES:
        d->task_manager_open = 0;
        (void)nextos_app_launch("napmgr");
        break;
    case MENU_CALCULATOR:
        d->task_manager_open = 0;
        (void)nextos_app_launch("calc");
        break;
    case MENU_NOTES:
        d->task_manager_open = 0;
        (void)nextos_app_launch("notes");
        break;
    case MENU_SETTINGS:
        d->task_manager_open = 0;
        (void)nextos_app_launch("settings");
        break;
    case MENU_SYSTEM_INFO:
        d->task_manager_open = 0;
        (void)nextos_app_launch("sysinfo");
        break;
    case MENU_CALENDAR:
        d->task_manager_open = 0;
        (void)nextos_app_launch("calendar");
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
    if (d->window_open) {
        struct rect wr=desktop_window_rect(d);
        if (rect_contains((struct rect){wr.x+wr.w-16,wr.y+wr.h-16,15,15},x,y)) {
            d->resizing=1; d->resize_last_x=x; d->resize_last_y=y;
            return SHELL_ACTION_NONE;
        }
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
            } else if (i == ICON_SETTINGS) {
                (void)nextos_app_launch("settings");
            } else if (i == ICON_FILE_MANAGER || i == ICON_MY_COMPUTER) {
                (void)nextos_app_launch("files");
            } else if (i == ICON_SYSTEM_INFO) {
                (void)nextos_app_launch("sysinfo");
            } else if (i == ICON_CALENDAR) {
                (void)nextos_app_launch("calendar");
            } else {
                nextos_app_stop();
                d->task_manager_open = 1;
                d->window_open = 0;
            }
            return SHELL_ACTION_NONE;
        }
    }
    return SHELL_ACTION_NONE;
}

void desktop_handle_click(struct desktop *d,struct shell *sh) { (void)click(d,sh,d->mouse_x,d->mouse_y); }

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

    /* NXUSR owns global shell controls. They must be processed before an
       active NAP client receives pointer events; otherwise Start is starved. */
    if (pressed && (rect_contains(desktop_start_button_rect(),d->mouse_x,d->mouse_y) ||
                    rect_contains(desktop_menu_rect(),d->mouse_x,d->mouse_y) ||
                    rect_contains(desktop_taskbar_button_rect(),d->mouse_x,d->mouse_y) ||
                    rect_contains(taskbar_quick_calc_rect(),d->mouse_x,d->mouse_y) ||
                    rect_contains(taskbar_quick_notes_rect(),d->mouse_x,d->mouse_y))) {
        return click(d,sh,d->mouse_x,d->mouse_y);
    }

    /* NAP windows are routed by NXUSR/NWM. Keep desktop shell controls above apps. */
    if (nextos_app_active()) return SHELL_ACTION_NONE;

    enum shell_action a = SHELL_ACTION_NONE;
    if (pressed) a = click(d, sh, d->mouse_x, d->mouse_y);
    if (!d->mouse_left) { d->dragging = 0; d->resizing = 0; }
    if (d->dragging) {
        d->win_x = d->mouse_x - d->drag_dx;
        d->win_y = d->mouse_y - d->drag_dy;
        clamp(d);
    }
    if (d->resizing && d->mouse_left) {
        d->win_w += d->mouse_x-d->resize_last_x;
        d->win_h += d->mouse_y-d->resize_last_y;
        d->resize_last_x=d->mouse_x; d->resize_last_y=d->mouse_y;
        if(d->win_w<280)d->win_w=280;
        if(d->win_h<190)d->win_h=190;
        if(d->win_w>W()-12)d->win_w=W()-12;
        if(d->win_h>H()-DESKTOP_TASKBAR_H-12)d->win_h=H()-DESKTOP_TASKBAR_H-12;
        clamp(d);
    }
    return a;
}

static void draw_wallpaper(void) {
    int sw = W();
    int sh = H() - DESKTOP_TASKBAR_H;
    if (sw <= 0 || sh <= 0) return;
    const uint32_t *pixels = wallpaper_pixels_get();
    uint32_t pw = wallpaper_width(), ph = wallpaper_height();
    if (!pixels || !pw || !ph) return;
    for (int y = 0; y < sh; ++y) {
        uint32_t wy = ((uint32_t)y * ph) / (uint32_t)sh;
        if (wy >= ph) wy = ph - 1u;
        const uint32_t *row = pixels + wy * pw;
        for (int x = 0; x < sw; ++x) {
            uint32_t wx = ((uint32_t)x * pw) / (uint32_t)sw;
            if (wx >= pw) wx = pw - 1u;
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
    } else if (i == ICON_NOTES) {
        gfx_fill(x + 5, y + 4, 21, 25, 0x00F8FAFCu);
        gfx_fill(x + 5, y + 4, 21, 5, 0x00F59E0Bu);
        gfx_hline(x + 8, y + 13, 14, 0x00475569u);
        gfx_hline(x + 8, y + 18, 14, 0x00475569u);
        gfx_hline(x + 8, y + 23, 9, 0x00475569u);
    } else if (i == ICON_SETTINGS) {
        gfx_fill(x + 5, y + 5, 22, 22, 0x003B82F6u);
        gfx_fill(x + 11, y + 11, 10, 10, 0x00E2E8F0u);
        gfx_fill(x + 14, y + 14, 4, 4, 0x003B82F6u);
    } else if (i == ICON_FILE_MANAGER || i == ICON_MY_COMPUTER) {
        gfx_fill(x + 4, y + 9, 25, 18, 0x00D69E36u);
        gfx_fill(x + 6, y + 6, 12, 5, 0x00F6C453u);
        gfx_fill(x + 7, y + 13, 19, 11, 0x00FFE29Au);
    } else if (i == ICON_SYSTEM_INFO) {
        gfx_fill(x + 4, y + 5, 25, 21, 0x001E293Bu);
        gfx_hline(x + 8, y + 10, 17, CYAN);
        gfx_vline(x + 9, y + 15, 7, CYAN);
        gfx_vline(x + 15, y + 13, 9, CYAN);
        gfx_vline(x + 21, y + 17, 5, CYAN);
    } else if (i == ICON_CALENDAR) {
        gfx_fill(x + 5, y + 5, 22, 23, 0x00F8FAFCu);
        gfx_fill(x + 5, y + 5, 22, 7, 0x00DC4564u);
        for (int rr=0; rr<2; ++rr) for (int cc=0; cc<3; ++cc)
            gfx_fill(x + 9 + cc*5, y + 16 + rr*5, 3, 3, 0x003B82F6u);
    } else {
        gfx_fill(x + 5, y + 5, 22, 22, ACCENT);
    }
}

static void draw_clipped_label(int x, int y, int max_w, const char *s, uint32_t fg) {
    char buf[48];
    int bytes = 0, width = 0;
    while (s[bytes]) {
        unsigned char lead = (unsigned char)s[bytes];
        int count = (lead < 0x80u) ? 1 : ((lead & 0xE0u) == 0xC0u ? 2 : 3);
        int advance = count == 1 ? GFX_ADVANCE : 9;
        if (width + advance > max_w || bytes + count >= (int)sizeof(buf)) break;
        for (int i = 0; i < count && s[bytes + i]; ++i) buf[bytes + i] = s[bytes + i];
        bytes += count;
        width += advance;
    }
    buf[bytes] = 0;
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

    const char *t1 = i == ICON_MY_COMPUTER ? nextos_tr("МОЙ ПК","MY PC")
                   : i == ICON_NAP_PACKAGES ? "NAP"
                   : i == ICON_TASK_MANAGER ? nextos_tr("МОНИТОР","MONITOR")
                   : i == ICON_CALCULATOR ? nextos_tr("КАЛЬКУЛЯТОР","CALCULATOR")
                   : i == ICON_NOTES ? nextos_tr("ЗАМЕТКИ","NOTES")
                   : i == ICON_SETTINGS ? nextos_tr("НАСТРОЙКИ","SETTINGS")
                   : i == ICON_FILE_MANAGER ? nextos_tr("ФАЙЛЫ","FILES")
                   : i == ICON_SYSTEM_INFO ? nextos_tr("СИСТЕМА","SYSTEM INFO")
                   : nextos_tr("КАЛЕНДАРЬ","CALENDAR");
    const char *t2 = i == ICON_MY_COMPUTER ? nextos_tr("ОБЗОР","BROWSE")
                   : i == ICON_NAP_PACKAGES ? nextos_tr("ПАКЕТЫ","PACKAGES")
                   : i == ICON_TASK_MANAGER ? nextos_tr("ЗАДАЧИ","TASKS")
                   : i == ICON_CALCULATOR ? nextos_tr("ПРИЛОЖЕНИЕ","APP")
                   : i == ICON_NOTES ? nextos_tr("РЕДАКТОР","EDITOR")
                   : i == ICON_SETTINGS ? nextos_tr("СИСТЕМА","SYSTEM")
                   : i == ICON_FILE_MANAGER ? nextos_tr("МЕНЕДЖЕР","MANAGER")
                   : i == ICON_SYSTEM_INFO ? nextos_tr("ИНФОРМАЦИЯ","INFORMATION")
                   : nextos_tr("ДАТА","DATE");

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
    gfx_text(w.x + 34, w.y + 15, nextos_tr("ТЕРМИНАЛ NEXTOS", "NEXTOS TERMINAL"), TEXT, BG2);
    gfx_fill(w.x + w.w - 30, w.y + 12, 16, 16, 0x00D85C6Au);
    gfx_text(w.x + w.w - 26, w.y + 16, "X", TEXT, 0x00D85C6Au);
    gfx_text(w.x + 14, w.y + 44, nextos_tr("КОМАНДЫ / ФАЙЛЫ / NAP", "COMMANDS / FILES / NAP"), MUTED, PANEL);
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
    gfx_fill(tx + gfx_text_width(prompt), py, 5, 12, TEXT);
    gfx_fill(w.x + 12, w.y + w.h - 30, w.w - 24, 18, BG2);
    gfx_text(w.x + 20, w.y + w.h - 25, nextos_tr("ТЕРМИНАЛ  |  ГОТОВ", "TERMINAL  |  READY"), MUTED, BG2);
    gfx_hline(w.x+w.w-12,w.y+w.h-4,8,MUTED);
    gfx_vline(w.x+w.w-4,w.y+w.h-12,8,MUTED);
}

static void draw_taskmgr(const struct desktop *d, const struct shell *sh) {
    int x = W() / 2 - 210, y = H() / 2 - 150;
    gfx_fill(x, y, 420, 300, PANEL);
    gfx_fill(x, y, 420, 42, BG2);
    gfx_fill(x + 14, y + 14, 12, 12, CYAN);
    gfx_text(x + 36, y + 15, nextos_tr("МОНИТОР СИСТЕМЫ", "SYSTEM MONITOR"), TEXT, BG2);
    gfx_fill(x + 386, y + 10, 22, 22, 0x00D85C6Au);
    gfx_text(x + 393, y + 16, "X", TEXT, 0x00D85C6Au);
    gfx_text(x + 18, y + 58, nextos_tr("ПАРАМЕТРЫ ЯДРА И ЭКРАНА", "KERNEL AND DISPLAY"), CYAN, PANEL);
    gfx_text(x + 18, y + 84, nextos_tr("ВИДЕОБУФЕР", "FRAMEBUFFER"), MUTED, PANEL);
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
    gfx_text(x + 18, y + 130, nextos_tr("ПОЗИЦИЯ КУРСОРА", "CURSOR POSITION"), MUTED, PANEL);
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
    gfx_text(x + 18, y + 176, nextos_tr("БУФЕР ТЕРМИНАЛА", "TERMINAL BUFFER"), MUTED, PANEL);
    gfx_text(x + 18, y + 194, nextos_tr("64 СТРОКИ ЖУРНАЛА", "64 LOG LINES"), TEXT, PANEL);
    gfx_text(x + 18, y + 222, nextos_tr("ПАМЯТЬ: НЕТ УЧЁТА (НЕТ АЛЛОКАТОРА)", "MEMORY: NOT TRACKED (NO ALLOCATOR)"), 0x00F2BD65u, PANEL);
    gfx_text(x + 18, y + 246, nextos_tr("ЦП: НЕТ МЕТРИК ТАЙМЕРА И ПЛАНИРОВЩИКА", "CPU: NO TIMER/SCHEDULER METRICS"), 0x00F2BD65u, PANEL);
    gfx_text(x + 18, y + 270, "KERNEL: X86_64 FREESTANDING", MUTED, PANEL);
    (void)sh;
}

static void menu_draw(const struct desktop *d) {
    struct rect m = desktop_menu_rect();
    gfx_fill(m.x, m.y, m.w, m.h, PANEL);
    int header_h = H() < 300 ? 24 : 38;
    gfx_fill(m.x, m.y, m.w, header_h, BG2);
    gfx_text(m.x + 12, m.y + (H() < 300 ? 8 : 14), "NEXTOS", TEXT, BG2);
    const char *labels[] = {
        nextos_tr("ТЕРМИНАЛ", "TERMINAL"),
        nextos_tr("ФАЙЛОВЫЙ МЕНЕДЖЕР", "FILE MANAGER"),
        nextos_tr("ЦЕНТР ПРИЛОЖЕНИЙ NAP", "NAP APP CENTER"),
        nextos_tr("КАЛЬКУЛЯТОР", "CALCULATOR"),
        nextos_tr("ЗАМЕТКИ", "NOTES"),
        nextos_tr("НАСТРОЙКИ", "SETTINGS"),
        nextos_tr("СИСТЕМА", "SYSTEM INFO"),
        nextos_tr("КАЛЕНДАРЬ", "CALENDAR"),
        nextos_tr("ДИСПЕТЧЕР ЗАДАЧ", "TASK MANAGER"),
        nextos_tr("ВЫКЛЮЧИТЬ", "SHUT DOWN")
    };
    for (int i = 0; i < MENU_ITEM_COUNT; i++) {
        struct rect r = desktop_menu_item_rect((enum menu_item)i);
        uint32_t bg = rect_contains(r, d->mouse_x, d->mouse_y) ? PANEL2 : PANEL;
        gfx_fill(r.x, r.y, r.w, r.h, bg);
        gfx_fill(r.x + 5, r.y + (r.h-12)/2, 12, 12,
                 i == MENU_SHUTDOWN ? 0x00D85C6Au : ACCENT);
        gfx_text(r.x + 24, r.y + (r.h - GFX_GLYPH_H)/2, labels[i], TEXT, bg);
    }
}

void desktop_draw_cursor(const struct desktop *d) {
    gfx_fill(d->mouse_x, d->mouse_y, 2, 12, TEXT);
    gfx_fill(d->mouse_x, d->mouse_y, 8, 2, TEXT);
    gfx_fill(d->mouse_x + 2, d->mouse_y + 2, 2, 7, TEXT);
}

static const char *localized_app_id(const char *id) {
    if (!id) return "ПРИЛОЖЕНИЕ";
    if (id[0] == 'c' && id[1] == 'a' && id[2] == 'l' && id[3] == 'c' && !id[4]) return nextos_tr("КАЛЬК", "CALC");
    if (id[0] == 'n' && id[1] == 'o' && id[2] == 't' && id[3] == 'e' && id[4] == 's' && !id[5]) return nextos_tr("ЗАМЕТКИ", "NOTES");
    if (id[0] == 'n' && id[1] == 'a' && id[2] == 'p' && id[3] == 'm' && id[4] == 'g' && id[5] == 'r' && !id[6]) return "ЦЕНТР NAP";
    return id;
}

static void draw_taskbar_btn(struct rect r, const char *label, int active, int hover) {
    uint32_t bg = active ? ACCENT : (hover ? PANEL2 : BG2);
    gfx_fill(r.x, r.y, r.w, r.h, bg);
    gfx_hline(r.x, r.y, r.w, active ? CYAN : LINE);
    gfx_hline(r.x, r.y + r.h - 1, r.w, LINE);
    gfx_vline(r.x, r.y, r.h, LINE);
    gfx_vline(r.x + r.w - 1, r.y, r.h, LINE);
    int tx = r.x + (r.w - gfx_text_width(label)) / 2;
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
    if (!active_app) {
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

    draw_taskbar_btn(r_menu, nextos_tr("МЕНЮ", "START"), d->start_open, rect_contains(r_menu, d->mouse_x, d->mouse_y));
    draw_taskbar_btn(r_term, nextos_tr("ТЕРМИНАЛ", "TERMINAL"), (!active_app && d->window_open), rect_contains(r_term, d->mouse_x, d->mouse_y));

    if (active_app) {
        draw_taskbar_btn(r_app, localized_app_id(active_app->id), 1, rect_contains(r_app, d->mouse_x, d->mouse_y));
    } else if (d->task_manager_open) {
        draw_taskbar_btn(r_app, "СИСТЕМА", 1, rect_contains(r_app, d->mouse_x, d->mouse_y));
    }

    int active_calc = active_app && active_app->id[0]=='c' && active_app->id[1]=='a' &&
                      active_app->id[2]=='l' && active_app->id[3]=='c' && !active_app->id[4];
    int active_notes = active_app && active_app->id[0]=='n' && active_app->id[1]=='o' &&
                       active_app->id[2]=='t' && active_app->id[3]=='e' &&
                       active_app->id[4]=='s' && !active_app->id[5];
    if (!active_calc)
        draw_taskbar_btn(r_qc, nextos_tr("КАЛЬК", "CALC"), 0, rect_contains(r_qc, d->mouse_x, d->mouse_y));
    if (!active_notes)
        draw_taskbar_btn(r_qn, nextos_tr("ЗАМЕТКИ", "NOTES"), 0, rect_contains(r_qn, d->mouse_x, d->mouse_y));

    gfx_text_overlay(W() - 96, ty + 14, "NEXTOS X64", CYAN);

    if (d->start_open) menu_draw(d);
}
