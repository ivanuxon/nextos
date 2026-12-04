/* SPDX-License-Identifier: MIT
 * NextOS SDK example: a small native GUI application.
 * Current stage: in-kernel app ABI prototype, not a loadable NAP binary.
 */
#include "app.h"

static unsigned clicks;
static struct gui_context input;

static void hello_start(void) {
    clicks = 0;
    input = (struct gui_context){ 0, 0, 0, 0, 0 };
}

static void hello_stop(void) { }

static void hello_event(const struct nextos_app_event *event) {
    if (!event) return;
    input.mouse_x = event->x;
    input.mouse_y = event->y;
    if (event->type == NEXTOS_APP_EVENT_MOUSE_DOWN && (event->buttons & 1u)) {
        input.mouse_pressed = 1;
        input.mouse_down = 1;
    } else if (event->type == NEXTOS_APP_EVENT_MOUSE_UP) {
        input.mouse_down = 0;
        input.mouse_pressed = 0;
    } else {
        input.mouse_pressed = 0;
    }
}

static void hello_draw(void) {
    gui_begin(&input);
    gui_window((struct rect){ 80, 60, 320, 190 }, "HELLO FROM NEXTOS");
    gui_label(100, 105, "YOUR FIRST NEXTOS GUI APP", GUI_COLOR_TEXT);
    gui_label(100, 130, "BUILT WITH THE NEXTOS GUI API", GUI_COLOR_MUTED);
    if (gui_button((struct rect){ 100, 170, 140, 30 }, "HELLO")) ++clicks;
    gui_label(100, 215, "BUTTON PRESSES:", GUI_COLOR_MUTED);
    /* The tiny built-in font currently supports digits; show a single digit. */
    char count[2] = { (char)('0' + (clicks % 10u)), 0 };
    gui_label(220, 215, count, GUI_COLOR_TEXT);
    gui_end();
    input.mouse_pressed = 0;
}

const struct nextos_app hello_gui_app = {
    NEXTOS_APP_ABI_VERSION, "example.hello", "Hello GUI",
    hello_start, hello_stop, hello_event, hello_draw
};
