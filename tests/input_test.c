/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "input.h"

#define SC_A      0x1E
#define SC_2      0x03
#define SC_MINUS  0x0C
#define SC_SEMI   0x27
#define SC_SPACE  0x39
#define SC_ENTER  0x1C
#define SC_BKSP   0x0E
#define SC_LSHIFT 0x2A
#define SC_RSHIFT 0x36
#define SC_CAPS   0x3A

static struct kbd_decoder kbd;

static int press(uint8_t sc) { return kbd_decode(&kbd, sc); }

static void test_keyboard(void) {
    kbd_decoder_init(&kbd);
    kbd_toggle_layout(&kbd); /* Existing ASCII tests exercise the EN layout. */
    CHECK_INT(press(SC_A), 'a');
    CHECK_INT(press(SC_A | 0x80), 0);               /* key release */
    CHECK_INT(press(SC_SPACE), ' ');
    CHECK_INT(press(SC_ENTER), '\n');
    CHECK_INT(press(SC_BKSP), '\b');
    CHECK_INT(press(SC_2), '2');

    /* Shift: letters and symbols */
    CHECK_INT(press(SC_LSHIFT), 0);
    CHECK_INT(press(SC_A), 'A');
    CHECK_INT(press(SC_2), '@');
    CHECK_INT(press(SC_MINUS), '_');
    CHECK_INT(press(SC_SEMI), ':');
    CHECK_INT(press(SC_LSHIFT | 0x80), 0);
    CHECK_INT(press(SC_A), 'a');                    /* shift released */
    CHECK_INT(press(SC_MINUS), '-');

    CHECK_INT(press(SC_RSHIFT), 0);
    CHECK_INT(press(SC_A), 'A');
    CHECK_INT(press(SC_RSHIFT | 0x80), 0);
    CHECK_INT(press(SC_A), 'a');

    /* Caps Lock flips letters only; Shift+Caps gives lowercase again. */
    CHECK_INT(press(SC_CAPS), 0);
    CHECK_INT(press(SC_A), 'A');
    CHECK_INT(press(SC_2), '2');
    press(SC_LSHIFT);
    CHECK_INT(press(SC_A), 'a');
    CHECK_INT(press(SC_2), '@');
    press(SC_LSHIFT | 0x80);
    press(SC_CAPS);
    CHECK_INT(press(SC_A), 'a');
}

static void test_keyboard_special(void) {
    kbd_decoder_init(&kbd);
    kbd_toggle_layout(&kbd);
    CHECK_INT(press(0xE0), 0);
    CHECK_INT(press(0x48), KEY_UP);
    CHECK_INT(press(0xE0), 0);
    CHECK_INT(press(0x50), KEY_DOWN);

    /* Release of an arrow key, and other extended keys, produce nothing. */
    press(0xE0); CHECK_INT(press(0xC8), 0);
    press(0xE0); CHECK_INT(press(0x4B), 0);         /* left arrow: unsupported */

    /* The fake-shift sequence (E0 2A) must not turn Shift on. */
    press(0xE0); CHECK_INT(press(SC_LSHIFT), 0);
    CHECK_INT(press(SC_A), 'a');

    /* Unknown / out-of-table scancodes are ignored. */
    CHECK_INT(press(0x58), 0);
    CHECK_INT(press(0x7F), 0);
    CHECK_INT(press(0x01), 0);                      /* Esc: no character */
}


static void test_russian_layout(void) {
    kbd_decoder_init(&kbd); /* RU is the default layout. */
    CHECK_INT(press(0x10), KEY_UNICODE_BASE + 0x0439); /* Й */
    CHECK_INT(press(0x10 | 0x80), 0);
    press(SC_LSHIFT);
    CHECK_INT(press(0x10), KEY_UNICODE_BASE + 0x0419); /* Й uppercase */
    press(SC_LSHIFT | 0x80);
    CHECK_INT(kbd_translate_ascii(&kbd, 'q'), KEY_UNICODE_BASE + 0x0439);
    CHECK_INT(kbd_translate_ascii(&kbd, 'Q'), KEY_UNICODE_BASE + 0x0419);
    kbd_toggle_layout(&kbd);
    CHECK_INT(press(SC_A), 'a');

    kbd_decoder_init(&kbd);
    press(SC_LSHIFT);
    CHECK_INT(press(0x38), KEY_LAYOUT_TOGGLE); /* Alt while Shift is held */
    CHECK_INT(kbd_is_russian(&kbd), 1); /* dispatch layer owns the actual switch */
    kbd_toggle_layout(&kbd);
    CHECK_INT(kbd_is_russian(&kbd), 0);
}

static void test_mouse(void) {
    struct mouse_decoder m;
    struct mouse_event ev;
    mouse_decoder_init(&m);

    /* Byte 0 always has bit 3 set; anything else at the start is noise. */
    CHECK_INT(mouse_decode(&m, 0x00, &ev), 0);
    CHECK_INT(m.cycle, 0);

    CHECK_INT(mouse_decode(&m, 0x09, &ev), 0);      /* left button + sync bit */
    CHECK_INT(mouse_decode(&m, 5, &ev), 0);
    CHECK_INT(mouse_decode(&m, 3, &ev), 1);
    CHECK_INT(ev.dx, 5);
    CHECK_INT(ev.dy, -3);                           /* PS/2 up becomes screen up (negative) */
    CHECK_INT(ev.left, 1);
    CHECK_INT(ev.right, 0);

    /* Negative movement (two's complement) and right button. */
    mouse_decode(&m, 0x0A, &ev);
    mouse_decode(&m, 0xFB, &ev);                    /* -5 */
    CHECK_INT(mouse_decode(&m, 0xFE, &ev), 1);      /* -2 */
    CHECK_INT(ev.dx, -5);
    CHECK_INT(ev.dy, 2);
    CHECK_INT(ev.left, 0);
    CHECK_INT(ev.right, 1);

    /* Overflow flags discard the corresponding axis. */
    mouse_decode(&m, 0x08 | 0x40, &ev);
    mouse_decode(&m, 100, &ev);
    mouse_decode(&m, 100, &ev);
    CHECK_INT(ev.dx, 0);
    CHECK_INT(ev.dy, -100);
    mouse_decode(&m, 0x08 | 0x80, &ev);
    mouse_decode(&m, 100, &ev);
    mouse_decode(&m, 100, &ev);
    CHECK_INT(ev.dx, 100);
    CHECK_INT(ev.dy, 0);

    /* Decoder keeps working across packets. */
    mouse_decode(&m, 0x08, &ev);
    mouse_decode(&m, 1, &ev);
    CHECK_INT(mouse_decode(&m, 1, &ev), 1);
}

int main(void) {
    test_keyboard();
    test_keyboard_special();
    test_russian_layout();
    test_mouse();
    return check_report("input_test");
}
