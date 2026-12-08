/* SPDX-License-Identifier: MIT */
/*
 * Renders the desktop into the back buffer on the host and exercises the mouse
 * logic (clicks, dragging, menus). Set NEXTOS_DUMP_PPM=<file> to save a frame.
 */
#include <stdlib.h>
#include "check.h"
#include "desktop.h"
#include "wallpaper.h"
#include "gfx.h"
#include "shell.h"
#include "app.h"
#include "nap_apps.h"
#include "lang.h"

#define W 800
#define H 600

static struct desktop d;
static struct shell sh;
static int apps_registered;

static void setup(void) {
    gfx_init(W, H);
    shell_init(&sh);
    desktop_init(&d);
    if (!apps_registered) { nap_apps_init(); apps_registered = 1; }
    nextos_app_stop();
}

static uint32_t px(int x, int y) { return gfx_backbuffer()[y * W + x]; }

static struct mouse_event ev(int dx, int dy, int left) {
    return (struct mouse_event){ dx, dy, left, 0 };
}

/* Move the pointer to (x, y) with the button up, then click and release. */
static enum shell_action click(int x, int y) {
    struct mouse_event mv = ev(x - d.mouse_x, y - d.mouse_y, 0);
    desktop_mouse(&d, &sh, &mv);
    struct mouse_event down = ev(0, 0, 1), up = ev(0, 0, 0);
    enum shell_action a = desktop_mouse(&d, &sh, &down);
    desktop_mouse(&d, &sh, &up);
    return a;
}

static void center(struct rect r, int *x, int *y) { *x = r.x + r.w / 2; *y = r.y + r.h / 2; }

static void dump_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint32_t c = gfx_backbuffer()[i];
        fputc((int)((c >> 16) & 0xFF), f);
        fputc((int)((c >> 8) & 0xFF), f);
        fputc((int)(c & 0xFF), f);
    }
    fclose(f);
}

static void test_drawing(void) {
    setup();
    shell_print(&sh, "Welcome to NextOS.");
    shell_print(&sh, "Type HELP, now; ok?");
    desktop_draw(&d, &sh);

    CHECK(px(700, 20) != 0);                               /* wallpaper is present */
    CHECK_INT(px(d.win_x + 100, d.win_y + 10), 0x00172439); /* title bar */
    CHECK_INT(px(d.win_x + 20, d.win_y + 300), 0x00081018); /* terminal background */
    CHECK_INT(px(400, H - 3), 0x00132033);                  /* taskbar panel */

    /* Text really lands in the terminal: some non-background pixel in the first row. */
    int lit = 0;
    for (int x = d.win_x + 20; x < d.win_x + 200; x++)
        for (int y = d.win_y + 60; y < d.win_y + 70; y++)
            if (px(x, y) == 0x0069D5E8) lit++;
    CHECK(lit > 20);

    /* Nothing is drawn past the terminal area into the status bar by the prompt. */
    struct rect w = desktop_window_rect(&d);
    CHECK_INT(px(w.x + w.w / 2, w.y + w.h - 27), 0x00172439);

    const char *path = getenv("NEXTOS_DUMP_PPM");
    if (path) dump_ppm(path);
}

/* '<' and '>' must be mirror images (the original font had them swapped). */
static void test_angle_glyphs(void) {
    setup();
    gfx_fill(0, 0, W, H, 0);
    gfx_text(10, 10, "<", 1, 0);
    gfx_text(30, 10, ">", 1, 0);
    int lt_apex = px(10 + 0, 10 + 3), gt_apex = px(30 + 4, 10 + 3);
    CHECK_INT(lt_apex, 1);                           /* '<' points left  */
    CHECK_INT(gt_apex, 1);                           /* '>' points right */
    CHECK_INT(px(10 + 4, 10 + 3), 0);
    CHECK_INT(px(30 + 0, 10 + 3), 0);
    for (int r = 0; r < GFX_GLYPH_H; r++)
        for (int c = 0; c < GFX_GLYPH_W; c++)
            CHECK_INT(px(10 + c, 10 + r), px(30 + (GFX_GLYPH_W - 1 - c), 10 + r));
}


static void test_cyrillic_text(void) {
    setup();
    gfx_fill(0, 0, W, H, 0);
    CHECK_INT(gfx_text_width("A"), 7);
    CHECK_INT(gfx_text_width("А"), 9);
    gfx_text(10, 10, "Привет, NextOS!", 0x00FFFFFFu, 0);
    int lit = 0;
    for (int y = 10; y < 22; ++y)
        for (int x = 10; x < 80; ++x)
            if (px(x, y) != 0) ++lit;
    CHECK(lit > 20);
}

static void test_clipping(void) {
    setup();
    gfx_fill(0, 0, W, H, 0);                         /* the back buffer persists between tests */
    gfx_fill(-50, -50, 100, 100, 0x123456);          /* partly off-screen */
    CHECK_INT(px(0, 0), 0x123456);
    CHECK_INT(px(49, 49), 0x123456);
    CHECK_INT(px(50, 50), 0);
    gfx_fill(W - 10, H - 10, 1000, 1000, 0xABCDEF);  /* extends past the right/bottom edge */
    CHECK_INT(px(W - 1, H - 1), 0xABCDEF);
    gfx_pixel(-1, 5, 1); gfx_pixel(5, -1, 1); gfx_pixel(W, 5, 1); gfx_pixel(5, H, 1);  /* must not crash */
    gfx_fill(0, 0, -5, 10, 1);                       /* empty rectangles are no-ops */
    gfx_text(W - 3, H - 3, "clip me, please;", 1, 2);
    CHECK(gfx_init(GFX_MAX_W + 1, 100) == 0);
    CHECK(gfx_init(0, 100) == 0);
    CHECK(gfx_init(W, H) == 1);
}

static void test_start_menu(void) {
    setup();
    int x, y;
    center(desktop_start_button_rect(), &x, &y);
    CHECK_INT(click(x, y), SHELL_ACTION_NONE);
    CHECK_INT(d.start_open, 1);
    click(x, y);                                     /* second click closes it */
    CHECK_INT(d.start_open, 0);

    /* Open the menu, close the window, then use the menu to bring it back. */
    d.window_open = 0;
    click(x, y);
    center(desktop_menu_item_rect(MENU_TERMINAL), &x, &y);
    click(x, y);
    CHECK_INT(d.window_open, 1);
    CHECK_INT(d.start_open, 0);

    /* "My Computer" now opens the real NAP File Manager. */
    center(desktop_start_button_rect(), &x, &y);
    click(x, y);
    center(desktop_menu_item_rect(MENU_MY_COMPUTER), &x, &y);
    click(x, y);
    CHECK(nextos_app_active() != 0);
    CHECK_STR(nextos_app_active()->id, "files");
    nextos_app_stop();

    /* Shut down. */
    center(desktop_start_button_rect(), &x, &y);
    click(x, y);
    center(desktop_menu_item_rect(MENU_SHUTDOWN), &x, &y);
    CHECK_INT(click(x, y), SHELL_ACTION_POWEROFF);

    /* Clicking elsewhere dismisses the menu without triggering anything. */
    center(desktop_start_button_rect(), &x, &y);
    click(x, y);
    CHECK_INT(d.start_open, 1);
    click(700, 300);
    CHECK_INT(d.start_open, 0);

    /* Menu rows never overlap each other. */
    for (int a = 0; a < MENU_ITEM_COUNT; a++)
        for (int b = a + 1; b < MENU_ITEM_COUNT; b++) {
            struct rect ra = desktop_menu_item_rect((enum menu_item)a);
            struct rect rb = desktop_menu_item_rect((enum menu_item)b);
            CHECK(ra.y + ra.h <= rb.y || rb.y + rb.h <= ra.y);
        }
}

static void test_window(void) {
    setup();
    int x, y;

    /* Close, then reopen from the taskbar. */
    center(desktop_close_rect(&d), &x, &y);
    click(x, y);
    CHECK_INT(d.window_open, 0);
    center(desktop_taskbar_button_rect(), &x, &y);
    click(x, y);
    CHECK_INT(d.window_open, 1);

    /* Minimize behaves like hide. */
    center(desktop_minimize_rect(&d), &x, &y);
    click(x, y);
    CHECK_INT(d.window_open, 0);

    /* Regression: a hidden window must not be draggable. */
    int old_x = d.win_x, old_y = d.win_y;
    struct rect t = desktop_title_rect(&d);
    click(t.x + 20, t.y + 5);
    struct mouse_event down = ev(0, 0, 1), drag = ev(40, 40, 1), up = ev(0, 0, 0);
    desktop_mouse(&d, &sh, &down);
    desktop_mouse(&d, &sh, &drag);
    desktop_mouse(&d, &sh, &up);
    CHECK_INT(d.win_x, old_x);
    CHECK_INT(d.win_y, old_y);
    CHECK_INT(d.dragging, 0);
}

static void test_drag(void) {
    setup();
    struct rect t = desktop_title_rect(&d);
    int grab_x = t.x + 30, grab_y = t.y + 5;
    int old_x = d.win_x, old_y = d.win_y;

    struct mouse_event mv = ev(grab_x - d.mouse_x, grab_y - d.mouse_y, 0);
    desktop_mouse(&d, &sh, &mv);
    struct mouse_event down = ev(0, 0, 1);
    desktop_mouse(&d, &sh, &down);
    CHECK_INT(d.dragging, 1);

    struct mouse_event drag = ev(50, 30, 1);
    desktop_mouse(&d, &sh, &drag);
    CHECK_INT(d.win_x, old_x + 50);
    CHECK_INT(d.win_y, old_y + 30);

    struct mouse_event up = ev(0, 0, 0);
    desktop_mouse(&d, &sh, &up);
    CHECK_INT(d.dragging, 0);
    struct mouse_event free_move = ev(20, 20, 0);
    desktop_mouse(&d, &sh, &free_move);
    CHECK_INT(d.win_x, old_x + 50);                  /* released: window stays put */

    /* Dragging far away keeps the window fully on screen, above the taskbar. */
    desktop_mouse(&d, &sh, &mv);
    t = desktop_title_rect(&d);
    mv = ev(t.x + 30 - d.mouse_x, t.y + 5 - d.mouse_y, 0);
    desktop_mouse(&d, &sh, &mv);
    desktop_mouse(&d, &sh, &down);
    struct mouse_event far_away = ev(2000, 2000, 1);
    desktop_mouse(&d, &sh, &far_away);
    CHECK_INT(d.win_x, W - DESKTOP_WIN_W);
    CHECK_INT(d.win_y, H - DESKTOP_TASKBAR_H - DESKTOP_WIN_H);
    struct mouse_event far_back = ev(-4000, -4000, 1);
    desktop_mouse(&d, &sh, &far_back);
    CHECK_INT(d.win_x, 0);
    CHECK_INT(d.win_y, 0);
    CHECK_INT(d.mouse_x, 0);
    desktop_mouse(&d, &sh, &up);
}

static void test_icons_and_clickthrough(void) {
    setup();
    int x, y;
    center(desktop_icon_rect(ICON_MY_COMPUTER), &x, &y);
    d.window_open = 0;
    click(x, y);
    CHECK(nextos_app_active() != 0);
    CHECK_STR(nextos_app_active()->id, "files");
    nextos_app_stop();

    /* A click inside the window must not reach an icon underneath it. */
    d.win_x = 0; d.win_y = 40;
    unsigned before = shell_log_count(&sh);
    center(desktop_icon_rect(ICON_MY_COMPUTER), &x, &y);
    if (rect_contains(desktop_window_rect(&d), x, y)) {
        click(x, y);
        CHECK_INT(shell_log_count(&sh), before);
    }
}


static void test_nap_app_registry_and_settings(void) {
    setup();
    CHECK_INT(nextos_app_count(), 7);
    CHECK(nextos_app_find("settings") != 0);
    CHECK(nextos_app_find("files") != 0);
    CHECK(nextos_app_find("sysinfo") != 0);
    CHECK(nextos_app_find("calendar") != 0);

    CHECK_INT(nextos_app_launch("settings"), 1);
    desktop_draw(&d, &sh); /* view-only apps must have a valid event callback */
    nextos_lang_set(NEXTOS_LANG_EN);
    CHECK_INT(nextos_lang_is_english(), 1);
    desktop_draw(&d, &sh);
    nextos_lang_set(NEXTOS_LANG_RU);
    CHECK_INT(nextos_lang_is_english(), 0);
    nextos_app_stop();

    CHECK_INT(nextos_app_launch("sysinfo"), 1);
    desktop_draw(&d, &sh);
    nextos_app_stop();
    CHECK_INT(nextos_app_launch("calendar"), 1);
    desktop_draw(&d, &sh);
    nextos_app_stop();
}


static void test_window_geometry_controls(void) {
    setup();
    CHECK_INT(nextos_app_launch("settings"), 1);
    struct rect a=nap_apps_window_rect();
    nap_apps_move_window(24,18);
    struct rect b=nap_apps_window_rect();
    CHECK_INT(b.x-a.x,24);
    CHECK_INT(b.y-a.y,18);
    nap_apps_resize_window(40,30);
    struct rect c=nap_apps_window_rect();
    CHECK_INT(c.w-b.w,40);
    CHECK_INT(c.h-b.h,30);
    nextos_app_stop();

    setup();
    struct rect before=desktop_window_rect(&d);
    struct mouse_event ev={.dx=before.x+before.w-5-d.mouse_x,
                           .dy=before.y+before.h-5-d.mouse_y,.left=1};
    (void)desktop_mouse(&d,&sh,&ev);
    ev=(struct mouse_event){.dx=18,.dy=14,.left=1};
    (void)desktop_mouse(&d,&sh,&ev);
    struct rect after=desktop_window_rect(&d);
    CHECK_INT(after.w,before.w+18);
    CHECK_INT(after.h,before.h+14);
}


static void test_start_menu_with_active_app(void) {
    setup();
    CHECK_INT(nextos_app_launch("calc"), 1);
    int x,y;
    center(desktop_start_button_rect(),&x,&y);
    CHECK_INT(click(x,y),SHELL_ACTION_NONE);
    CHECK_INT(d.start_open,1);
    /* The menu is a shell surface above the app and remains interactive. */
    struct rect mr=desktop_menu_item_rect(MENU_SETTINGS);
    center(mr,&x,&y);
    CHECK_INT(click(x,y),SHELL_ACTION_NONE);
    CHECK_INT(d.start_open,0);
    CHECK(nextos_app_active()!=0);
    CHECK_STR(nextos_app_active()->id,"settings");
    nextos_app_stop();
}

static void test_small_screen(void) {
    gfx_init(640, 480);
    shell_init(&sh);
    desktop_init(&d);
    CHECK(d.win_x + desktop_window_rect(&d).w <= 640);
    CHECK(d.win_y + desktop_window_rect(&d).h <= 480 - DESKTOP_TASKBAR_H);
    desktop_draw(&d, &sh);                           /* must not write out of bounds (ASan) */

    gfx_init(320, 200);
    desktop_init(&d);
    struct rect menu = desktop_menu_rect();
    CHECK(menu.x >= 0 && menu.y >= 0);
    CHECK(menu.x + menu.w <= 320);
    CHECK(menu.y + menu.h <= 200 - DESKTOP_TASKBAR_H);
    for (int i=0; i<MENU_ITEM_COUNT; ++i) {
        struct rect item = desktop_menu_item_rect((enum menu_item)i);
        CHECK(rect_contains(menu, item.x, item.y));
        CHECK(item.x + item.w <= menu.x + menu.w);
        CHECK(item.y + item.h <= menu.y + menu.h);
    }
    desktop_draw(&d, &sh);
    gfx_init(W, H);
}


static void test_wallpaper_selection(void) {
    CHECK_INT(wallpaper_set(NEXTOS_WALLPAPER_DEFAULT),1);
    CHECK_INT(wallpaper_get(),NEXTOS_WALLPAPER_DEFAULT);
    CHECK(wallpaper_pixels_get()!=0);
    CHECK_INT(wallpaper_width(),640);
    CHECK_INT(wallpaper_height(),360);
    CHECK_INT(wallpaper_set(NEXTOS_WALLPAPER_CUSTOM),1);
    CHECK_INT(wallpaper_get(),NEXTOS_WALLPAPER_CUSTOM);
    CHECK(wallpaper_pixels_get()!=0);
    CHECK_INT(wallpaper_width(),640);
    CHECK_INT(wallpaper_height(),360);
    CHECK_INT(wallpaper_set(99),0);
    CHECK_INT(wallpaper_get(),NEXTOS_WALLPAPER_CUSTOM);
    (void)wallpaper_set(NEXTOS_WALLPAPER_DEFAULT);
}

int main(void) {
    test_wallpaper_selection();
    test_drawing();
    test_angle_glyphs();
    test_cyrillic_text();
    test_clipping();
    test_start_menu();
    test_window();
    test_drag();
    test_icons_and_clickthrough();
    test_nap_app_registry_and_settings();
    test_window_geometry_controls();
    test_start_menu_with_active_app();
    test_small_screen();
    return check_report("render_test");
}
