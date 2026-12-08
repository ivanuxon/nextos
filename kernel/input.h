/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_INPUT_H
#define NEXTOS_INPUT_H

#include <stdint.h>

/*
 * Hardware-independent decoders for PS/2 byte streams.
 * They hold no global state, so they can be unit-tested on the host.
 */

/* Keyboard: scancode set 1 -> key code. Printable English keys return ASCII; Russian letters return KEY_UNICODE_BASE +
 * Unicode code point. '\b' and '\n' are returned as-is; special keys are >= 0x100. */
#define KEY_UP   0x100
#define KEY_DOWN 0x101
#define KEY_LAYOUT_TOGGLE 0x102
#define KEY_UNICODE_BASE 0x1000

struct kbd_decoder {
    uint8_t shift;
    uint8_t caps;
    uint8_t extended;   /* previous byte was the 0xE0 prefix */
    uint8_t alt;
    uint8_t layout;     /* 0 = English, 1 = Russian */
    uint8_t combo_latched;
};

void kbd_decoder_init(struct kbd_decoder *d);
/* Feed one scancode byte. Returns a key code, or 0 if nothing was produced. */
int kbd_decode(struct kbd_decoder *d, uint8_t scancode);
void kbd_toggle_layout(struct kbd_decoder *d);
int kbd_is_russian(const struct kbd_decoder *d);
/* Convert USB-HID ASCII output using the active keyboard layout. */
int kbd_translate_ascii(const struct kbd_decoder *d, int key);

/* Mouse: standard 3-byte PS/2 packets. */
struct mouse_decoder {
    uint8_t packet[3];
    uint8_t cycle;
};

struct mouse_event {
    int dx;
    int dy;             /* screen orientation: positive = down */
    int left;
    int right;
};

void mouse_decoder_init(struct mouse_decoder *d);
/* Feed one byte. Returns 1 and fills *ev when a full packet was decoded. */
int mouse_decode(struct mouse_decoder *d, uint8_t byte, struct mouse_event *ev);

#endif
