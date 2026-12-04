#include "gui.h"
#include "check.h"

int main(void) {
    CHECK(gfx_init(320, 200));
    struct gui_context ctx = { 20, 20, 1, 1, 0 };
    gui_begin(&ctx);
    CHECK(gui_point_in((struct rect){ 10, 10, 20, 20 }, 20, 20));
    CHECK(!gui_point_in((struct rect){ 10, 10, 20, 20 }, 30, 20));
    CHECK(gui_button((struct rect){ 10, 10, 80, 24 }, "CLICK"));
    ctx.mouse_x = 200; ctx.mouse_y = 150;
    gui_begin(&ctx);
    CHECK(!gui_button((struct rect){ 10, 10, 80, 24 }, "CLICK"));
    gui_window((struct rect){ 4, 4, 200, 120 }, "TEST WINDOW");
    gui_label(12, 40, "HELLO", GUI_COLOR_TEXT);
    gui_separator(10, 60, 100);
    gui_end();
    CHECK(gfx_backbuffer()[5u * gfx_width() + 5u] == GUI_COLOR_TITLE);
    return check_report("gui_test");
}
