/* SPDX-License-Identifier: MIT */
#include "nap_apps.h"
#include "gui.h"
#include "input.h"
#include "nap.h"
#include "vfs.h"
#include "lang.h"
#include "wallpaper.h"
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

static struct rect centered_window(int desired_w, int desired_h) {
    int sw = (int)gfx_width(), sh = (int)gfx_height();
    int w = desired_w < sw - 12 ? desired_w : sw - 12;
    int h = desired_h < sh - 12 ? desired_h : sh - 12;
    if (w < 180) w = sw;
    if (h < 120) h = sh;
    return (struct rect){ (sw - w) / 2, (sh - h) / 2, w, h };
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
    struct rect win = centered_window(280, 240);
    gui_window(win, nextos_tr("КАЛЬКУЛЯТОР", "CALCULATOR"));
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

    int gap = win.h < 210 ? 3 : 6;
    int bw = (win.w - 28 - 3 * gap) / 4;
    int bh = (win.h - 102 - 3 * gap) / 4;
    if (bw < 16) bw = 16;
    if (bh < 16) bh = 16;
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
    .name = "Калькулятор",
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
static int notes_focused;
static char notes_status[48];

static void notes_start(void) {
    notes_focused = 0;
    const char *existing = vfs_read(NOTES_PATH);
    if (existing) {
        copy_str(notes_buf, sizeof notes_buf, existing);
        copy_str(notes_status, sizeof notes_status, nextos_tr("ЗАГРУЖЕНО: /DOCUMENTS/WELCOME.TXT","LOADED: /DOCUMENTS/WELCOME.TXT"));
    } else {
        copy_str(notes_buf, sizeof notes_buf, "ПРИВЕТ ИЗ NAP NOTES");
        copy_str(notes_status, sizeof notes_status, nextos_tr("НОВЫЙ ДОКУМЕНТ","NEW DOCUMENT"));
    }
}

static void notes_stop(void) { }

static void notes_save(void) {
    if (!vfs_isdir("/documents")) {
        (void)vfs_mkdir("/documents");
    }
    if (vfs_write(NOTES_PATH, notes_buf)) {
        copy_str(notes_status, sizeof notes_status, nextos_tr("СОХРАНЕНО В VFS","SAVED TO VFS"));
    } else {
        copy_str(notes_status, sizeof notes_status, nextos_tr("ОШИБКА СОХРАНЕНИЯ","SAVE ERROR"));
    }
}

static void notes_event(const struct nextos_app_event *ev) {
    if (!ev) return;
    if (ev->type == NEXTOS_APP_EVENT_MOUSE_DOWN) {
        struct rect win = centered_window(380, 220);
        struct rect area = { win.x + 14, win.y + 38, win.w - 28, 96 };
        notes_focused = ev->x >= area.x && ev->x < area.x + area.w &&
                        ev->y >= area.y && ev->y < area.y + area.h;
        return;
    }
    if (ev->type != NEXTOS_APP_EVENT_KEY || !notes_focused) return;
    int k = ev->key;
    if (k == '\b') {
        size_t n = str_len(notes_buf);
        if (n) {
            size_t pos = n - 1u;
            while (pos && (((unsigned char)notes_buf[pos] & 0xC0u) == 0x80u)) --pos;
            notes_buf[pos] = 0;
        }
    } else if (k == '\n' || k == '\r') {
        notes_save();
    } else if (k >= 32 && k <= 126) {
        size_t n = str_len(notes_buf);
        if (n + 1u < NOTES_BUF_MAX) { notes_buf[n] = (char)k; notes_buf[n + 1] = 0; }
    } else if (k >= KEY_UNICODE_BASE + 0x400 && k <= KEY_UNICODE_BASE + 0x4FF) {
        uint32_t cp = (uint32_t)(k - KEY_UNICODE_BASE);
        char enc[3]; unsigned count;
        if (cp < 0x800u) { enc[0]=(char)(0xC0u|(cp>>6)); enc[1]=(char)(0x80u|(cp&0x3Fu)); count=2; }
        else { enc[0]=(char)(0xE0u|(cp>>12)); enc[1]=(char)(0x80u|((cp>>6)&0x3Fu)); enc[2]=(char)(0x80u|(cp&0x3Fu)); count=3; }
        size_t n = str_len(notes_buf);
        if (n + count < NOTES_BUF_MAX) { for (unsigned i=0;i<count;i++) notes_buf[n+i]=enc[i]; notes_buf[n+count]=0; }
    }
}

static void draw_wrapped_text(struct rect area, const char *text) {
    gfx_fill(area.x, area.y, area.w, area.h, GUI_COLOR_FIELD);
    gfx_fill(area.x, area.y, area.w, 1, GUI_COLOR_ACCENT);
    gfx_fill(area.x, area.y + area.h - 1, area.w, 1, GUI_COLOR_ACCENT);
    gfx_fill(area.x, area.y, 1, area.h, GUI_COLOR_ACCENT);
    gfx_fill(area.x + area.w - 1, area.y, 1, area.h, GUI_COLOR_ACCENT);

    int max_rows = (area.h - 12) / 14;
    if (max_rows < 1) max_rows = 1;
    size_t pos = 0, total = str_len(text);
    for (int row = 0; row < max_rows && pos < total; ++row) {
        char line[96];
        int bytes = 0, width = 0;
        while (pos < total) {
            unsigned char lead = (unsigned char)text[pos];
            if (lead == '\n' || lead == '\r') { ++pos; break; }
            int count = lead < 0x80u ? 1 : ((lead & 0xE0u) == 0xC0u ? 2 : 3);
            int advance = count == 1 ? GFX_ADVANCE : 9;
            if (width + advance > area.w - 14 || bytes + count >= (int)sizeof(line)) break;
            for (int i = 0; i < count && pos < total; ++i) line[bytes++] = text[pos++];
            width += advance;
        }
        line[bytes] = 0;
        gui_label(area.x + 7, area.y + 7 + row * 14, line, GUI_COLOR_TEXT);
    }
}

static void notes_draw_caret(struct rect area) {
    if (!notes_focused) return;
    int x = area.x + 8, y = area.y + 7;
    int max_x = area.x + area.w - 8;
    const unsigned char *p = (const unsigned char *)notes_buf;
    while (*p) {
        if (*p == '\n') { x = area.x + 8; y += 14; ++p; continue; }
        unsigned adv = (*p < 0x80u) ? 7u : 9u;
        if (x + (int)adv > max_x) { x = area.x + 8; y += 14; }
        if ((*p & 0xC0u) == 0xC0u) {
            unsigned need = ((*p & 0xE0u) == 0xC0u) ? 2u : 3u;
            while (need-- && *p) ++p;
        } else ++p;
    }
    if (y + 12 < area.y + area.h - 2)
        gfx_fill(x, y, 2, 11, GUI_COLOR_TEXT);
}

static void notes_draw(void) {
    struct rect win = centered_window(380, 220);
    gui_window(win, nextos_tr("ЗАМЕТКИ - WELCOME.TXT", "NOTES - WELCOME.TXT"));
    if (draw_close_button(win)) {
        nextos_app_stop();
        return;
    }

    struct rect area = { win.x + 14, win.y + 38, win.w - 28, 96 };
    draw_wrapped_text(area, notes_buf);
    notes_draw_caret(area);

    struct rect btn_save = { win.x + 14, win.y + 146, 100, 28 };
    struct rect btn_clr  = { win.x + 124, win.y + 146, 100, 28 };
    if (gui_button(btn_save, nextos_tr("СОХРАНИТЬ", "SAVE"))) notes_save();
    if (gui_button(btn_clr, nextos_tr("ОЧИСТИТЬ", "CLEAR"))) {
        notes_buf[0] = 0;
        copy_str(notes_status, sizeof notes_status, nextos_tr("ОЧИЩЕНО","CLEARED"));
    }

    gui_label(win.x + 14, win.y + 186, notes_status, GUI_COLOR_MUTED);
}

static const struct nextos_app nap_notes_app = {
    .abi_version = NEXTOS_APP_ABI_VERSION,
    .id = "notes",
    .name = "Заметки",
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
    copy_str(mgr_msg, sizeof mgr_msg, demo_valid ? nextos_tr("МАНИФЕСТ NAP1: OK","NAP1 MANIFEST: OK") : nextos_tr("ОШИБКА МАНИФЕСТА","MANIFEST ERROR"));
}

static void mgr_stop(void) { }

static void mgr_event(const struct nextos_app_event *ev) {
    (void)ev;
}

static void mgr_draw(void) {
    struct rect win = centered_window(390, 220);
    gui_window(win, nextos_tr("МЕНЕДЖЕР ПАКЕТОВ NAP", "NAP PACKAGE MANAGER"));
    if (draw_close_button(win)) {
        nextos_app_stop();
        return;
    }

    if (demo_valid) {
        char line_name[64]; copy_str(line_name,sizeof line_name,nextos_tr("ПАКЕТ: ","PACKAGE: "));
        char line_ver[64]; copy_str(line_ver,sizeof line_ver,nextos_tr("ВЕРСИЯ: ","VERSION: "));
        char line_arch[64]; copy_str(line_arch,sizeof line_arch,nextos_tr("АРХИТЕКТУРА: ","ARCHITECTURE: "));
        copy_str(line_name + str_len(line_name), sizeof line_name - str_len(line_name), demo_pkg.name);
        copy_str(line_ver + str_len(line_ver), sizeof line_ver - str_len(line_ver), demo_pkg.version);
        copy_str(line_arch + str_len(line_arch), sizeof line_arch - str_len(line_arch), demo_pkg.architecture);

        gui_label(win.x + 16, win.y + 42, line_name, GUI_COLOR_TEXT);
        gui_label(win.x + 16, win.y + 58, line_ver,  GUI_COLOR_TEXT);
        gui_label(win.x + 16, win.y + 74, line_arch, GUI_COLOR_MUTED);
        gui_label(win.x + 16, win.y + 92, demo_pkg.description, GUI_COLOR_MUTED);
    }

    struct rect btn_calc  = { win.x + 16,  win.y + 122, 110, 28 };
    struct rect btn_notes = { win.x + 136, win.y + 122, 110, 28 };
    struct rect btn_check = { win.x + 256, win.y + 122, 116, 28 };

    if (gui_button(btn_calc, nextos_tr("КАЛЬКУЛЯТОР", "CALCULATOR"))) {
        (void)nextos_app_launch("calc");
        return;
    }
    if (gui_button(btn_notes, nextos_tr("ЗАМЕТКИ", "NOTES"))) {
        (void)nextos_app_launch("notes");
        return;
    }
    if (gui_button(btn_check, nextos_tr("ПРОВЕРИТЬ", "VALIDATE"))) {
        demo_valid = (nap_parse_manifest(nap_demo_manifest(), &demo_pkg) == NAP_OK);
        copy_str(mgr_msg, sizeof mgr_msg, demo_valid ? nextos_tr("ПОВТОРНАЯ ПРОВЕРКА: OK","REVALIDATION: OK") : nextos_tr("НЕВЕРНЫЙ МАНИФЕСТ","INVALID MANIFEST"));
        if (bound_shell) shell_print(bound_shell, nextos_tr("Менеджер NAP: манифест успешно проверен.","NAP Manager: manifest validated."));
    }

    gui_label(win.x + 16, win.y + 168, mgr_msg, GUI_COLOR_ACCENT);
}

static const struct nextos_app nap_mgr_app = {
    .abi_version = NEXTOS_APP_ABI_VERSION,
    .id = "napmgr",
    .name = "Центр приложений NAP",
    .start = mgr_start,
    .stop = mgr_stop,
    .event = mgr_event,
    .draw = mgr_draw
};


/* App ABI requires an event callback even for view-only applications. */
static void view_only_event(const struct nextos_app_event *ev) { (void)ev; }

/* Built-in bilingual settings, VFS browser, system information and calendar. */
static int app_offset_x, app_offset_y, app_extra_w, app_extra_h;
static const struct nextos_app *geometry_owner;
static struct rect app_window(int w, int h) {
    int sw=(int)gfx_width(), sh=(int)gfx_height();
    w += app_extra_w; h += app_extra_h;
    if(w>sw-12) w=sw-12;
    if(h>sh-12) h=sh-12;
    if (w < 220) w = 220;
    if (h < 150) h = 150;
    int x=(sw-w)/2+app_offset_x, y=(sh-h)/2+app_offset_y;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > sw) x = sw - w;
    if (y + h > sh) y = sh - h;
    return (struct rect){x,y,w,h};
}
struct rect nap_apps_window_rect(void) {
    const struct nextos_app *a=nextos_app_active();
    if(!a) { geometry_owner=0; app_offset_x=app_offset_y=app_extra_w=app_extra_h=0; return (struct rect){0,0,0,0}; }
    if(a!=geometry_owner) { geometry_owner=a; app_offset_x=app_offset_y=app_extra_w=app_extra_h=0; }
    if(a->id[0]=='c' && a->id[1]=='a') return app_window(280,240);
    if(a->id[0]=='n' && a->id[1]=='o' && a->id[2]=='t') return app_window(380,220);
    if(a->id[0]=='n' && a->id[1]=='a' && a->id[2]=='p') return app_window(390,220);
    if(a->id[0]=='f') return app_window(460,330);
    if(a->id[0]=='s' && a->id[1]=='e') return app_window(500,350);
    if(a->id[0]=='s') return app_window(400,260);
    return app_window(360,270);
}
void nap_apps_move_window(int dx,int dy) { app_offset_x+=dx; app_offset_y+=dy; }
void nap_apps_resize_window(int dw,int dh) {
    app_extra_w+=dw; app_extra_h+=dh;
    if (app_extra_w > 240) app_extra_w = 240;
    if (app_extra_w < -120) app_extra_w = -120;
    if (app_extra_h > 180) app_extra_h = 180;
    if (app_extra_h < -100) app_extra_h = -100;
}
static void settings_draw(void) {
    struct rect w=app_window(500,350);
    gui_window(w,nextos_tr("НАСТРОЙКИ NEXTOS","NEXTOS SETTINGS"));
    if(draw_close_button(w)){nextos_app_stop();return;}

    gui_label(w.x+18,w.y+44,nextos_tr("ПЕРСОНАЛИЗАЦИЯ","PERSONALIZATION"),GUI_COLOR_ACCENT);
    gui_label(w.x+18,w.y+68,nextos_tr("ОБОИ РАБОЧЕГО СТОЛА","DESKTOP WALLPAPER"),GUI_COLOR_MUTED);

    int gap=14, card_w=(w.w-36-gap)/2;
    struct rect first={w.x+18,w.y+96,card_w,126};
    struct rect second={w.x+18+card_w+gap,w.y+96,card_w,126};
    gfx_fill(first.x,first.y,first.w,first.h,0x00152235u);
    gfx_fill(second.x,second.y,second.w,second.h,0x00152235u);
    /* Real thumbnail previews, independent from the currently selected wallpaper. */
    int selected_before=wallpaper_get();
    (void)wallpaper_set(NEXTOS_WALLPAPER_DEFAULT);
    const uint32_t *default_pixels=wallpaper_pixels_get();
    uint32_t default_w=wallpaper_width(),default_h=wallpaper_height();
    for(int py=0;py<65;py++)for(int px=0;px<first.w-16;px++)
        gfx_pixel(first.x+8+px,first.y+8+py,
            default_pixels[(uint32_t)py*default_h/65u*default_w+
                           (uint32_t)px*default_w/(uint32_t)(first.w-16)]);
    (void)wallpaper_set(NEXTOS_WALLPAPER_CUSTOM);
    const uint32_t *custom_pixels=wallpaper_pixels_get();
    uint32_t custom_w=wallpaper_width(),custom_h=wallpaper_height();
    for(int py=0;py<65;py++)for(int px=0;px<second.w-16;px++)
        gfx_pixel(second.x+8+px,second.y+8+py,
            custom_pixels[(uint32_t)py*custom_h/65u*custom_w+
                          (uint32_t)px*custom_w/(uint32_t)(second.w-16)]);
    (void)wallpaper_set(selected_before);

    int selected=wallpaper_get();
    if(selected==NEXTOS_WALLPAPER_DEFAULT)
        gui_label(first.x+10,first.y+80,nextos_tr("✓ NEXTOS DEFAULT","✓ NEXTOS DEFAULT"),GUI_COLOR_ACCENT);
    else
        gui_label(first.x+10,first.y+80,"NEXTOS DEFAULT",GUI_COLOR_TEXT);
    if(selected==NEXTOS_WALLPAPER_CUSTOM)
        gui_label(second.x+10,second.y+80,nextos_tr("✓ CUSTOM WALLPAPER","✓ CUSTOM WALLPAPER"),GUI_COLOR_ACCENT);
    else
        gui_label(second.x+10,second.y+80,"CUSTOM WALLPAPER",GUI_COLOR_TEXT);

    if(gui_button((struct rect){first.x,first.y+96,first.w,28},
                  nextos_tr("СТАНДАРТНЫЕ","DEFAULT")))
        (void)wallpaper_set(NEXTOS_WALLPAPER_DEFAULT);
    if(gui_button((struct rect){second.x,second.y+96,second.w,28},
                  nextos_tr("МОИ ОБОИ","MY WALLPAPER")))
        (void)wallpaper_set(NEXTOS_WALLPAPER_CUSTOM);

    gui_separator(w.x+18,w.y+238,w.w-36);
    gui_label(w.x+18,w.y+252,
        nextos_tr("Изображения встроены в систему.","Both images are bundled with NXOS."),
        GUI_COLOR_MUTED);
    gui_label(w.x+18,w.y+276,
        nextos_tr("Обои меняются сразу после выбора.","Wallpaper changes immediately after selection."),
        GUI_COLOR_MUTED);
}
static const struct nextos_app nap_settings_app={.abi_version=NEXTOS_APP_ABI_VERSION,.id="settings",.name="Settings",.event=view_only_event,.draw=settings_draw};

static char files_path[96]="/";
static void files_start(void){copy_str(files_path,sizeof files_path,"/");}
static void files_event(const struct nextos_app_event *ev){
    if(!ev||ev->type!=NEXTOS_APP_EVENT_KEY||ev->key!='\b')return;
    size_t n=str_len(files_path); if(n<=1)return;
    while(n>1&&files_path[n-1]!='/')files_path[--n]=0;
    if(n>1)files_path[n-1]=0;
}
static void files_draw(void){
    struct rect w=app_window(460,330);
    gui_window(w,nextos_tr("ФАЙЛОВЫЙ МЕНЕДЖЕР","FILE MANAGER"));
    if(draw_close_button(w)){nextos_app_stop();return;}
    gui_label(w.x+16,w.y+42,files_path,GUI_COLOR_ACCENT);
    const char *names[12]; unsigned n=vfs_list(files_path,names,12);
    if(!n)gui_label(w.x+16,w.y+72,nextos_tr("Папка пуста","Folder is empty"),GUI_COLOR_MUTED);
    for(unsigned i=0;i<n&&i<10;i++)gui_label(w.x+18,w.y+70+(int)i*17,names[i],GUI_COLOR_TEXT);
    gui_label(w.x+16,w.y+w.h-32,nextos_tr("Backspace: родительская папка","Backspace: parent folder"),GUI_COLOR_MUTED);
}
static const struct nextos_app nap_files_app={.abi_version=NEXTOS_APP_ABI_VERSION,.id="files",.name="File Manager",.start=files_start,.event=files_event,.draw=files_draw};

static void sysinfo_draw(void){
    struct rect w=app_window(400,260);
    gui_window(w,nextos_tr("СВЕДЕНИЯ О СИСТЕМЕ","SYSTEM INFORMATION"));
    if(draw_close_button(w)){nextos_app_stop();return;}
    gui_label(w.x+18,w.y+52,"NextOS x86_64",GUI_COLOR_ACCENT);
    gui_label(w.x+18,w.y+82,nextos_tr("Загрузчик: GRUB / Multiboot2","Bootloader: GRUB / Multiboot2"),GUI_COLOR_TEXT);
    gui_label(w.x+18,w.y+108,nextos_tr("Графика: RGB framebuffer","Graphics: RGB framebuffer"),GUI_COLOR_TEXT);
    gui_label(w.x+18,w.y+134,nextos_tr("Пакеты: NAP","Packages: NAP"),GUI_COLOR_TEXT);
    gui_label(w.x+18,w.y+160,nextos_tr("Файловая система: VFS","Filesystem: VFS"),GUI_COLOR_TEXT);
    gui_label(w.x+18,w.y+196,nextos_tr("Архитектура: 64-разрядная","Architecture: 64-bit"),GUI_COLOR_MUTED);
}
static const struct nextos_app nap_sysinfo_app={.abi_version=NEXTOS_APP_ABI_VERSION,.id="sysinfo",.name="System Information",.event=view_only_event,.draw=sysinfo_draw};

static void calendar_draw(void){
    struct rect w=app_window(360,270);
    gui_window(w,nextos_tr("КАЛЕНДАРЬ","CALENDAR"));
    if(draw_close_button(w)){nextos_app_stop();return;}
    gui_label(w.x+18,w.y+48,nextos_tr("ПЛАНИРОВЩИК","PLANNER"),GUI_COLOR_ACCENT);
    const char *ru[]={"ПН","ВТ","СР","ЧТ","ПТ","СБ","ВС"};
    const char *en[]={"MO","TU","WE","TH","FR","SA","SU"};
    const char **days=nextos_lang_is_english()?en:ru;
    for(int i=0;i<7;i++)gui_label(w.x+20+i*43,w.y+78,days[i],GUI_COLOR_MUTED);
    for(int i=0;i<31;i++){
        char num[3]={(char)('0'+(i+1)/10),(char)('0'+(i+1)%10),0};
        if(num[0]=='0'){num[0]=num[1];num[1]=0;}
        gui_label(w.x+20+(i%7)*43,w.y+104+(i/7)*27,num,GUI_COLOR_TEXT);
    }
    gui_label(w.x+18,w.y+w.h-28,nextos_tr("Демонстрационный календарь","Demo calendar"),GUI_COLOR_MUTED);
}
static const struct nextos_app nap_calendar_app={.abi_version=NEXTOS_APP_ABI_VERSION,.id="calendar",.name="Calendar",.event=view_only_event,.draw=calendar_draw};

/* ============================================================================
 * Public API
 * ============================================================================ */

void nap_apps_init(void) {
    (void)nextos_app_register(&nap_calc_app);
    (void)nextos_app_register(&nap_notes_app);
    (void)nextos_app_register(&nap_mgr_app);
    (void)nextos_app_register(&nap_settings_app);
    (void)nextos_app_register(&nap_files_app);
    (void)nextos_app_register(&nap_sysinfo_app);
    (void)nextos_app_register(&nap_calendar_app);
}

void nap_apps_bind_shell(struct shell *sh) {
    bound_shell = sh;
}

void nap_apps_draw_active(void) {
    if (!nextos_app_active()) return;
    (void)nap_apps_window_rect();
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
    struct rect wr=nap_apps_window_rect();
    gfx_hline(wr.x+wr.w-12,wr.y+wr.h-3,9,GUI_COLOR_MUTED);
    gfx_vline(wr.x+wr.w-3,wr.y+wr.h-12,9,GUI_COLOR_MUTED);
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
        const struct nextos_app *target=nextos_app_active();
        gui_begin(&ctx);
        nextos_app_draw();
        gui_end();
        /* A close button may stop the target during draw. Never leak that
           click into the newly focused application. */
        if (target && nextos_app_active()==target) nextos_app_dispatch(&ev);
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
