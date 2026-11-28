/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_INPUT_H
#define NEXTOS_INPUT_H

#include <stdint.h>

/*
 * Hardware-independent decoders for PS/2 byte streams.
 * They hold no global state, so they can be unit-tested on the host.
 */

/* Keyboard: scancode set 1 -> key code. Printable keys return their ASCII
 * value; '\b' and '\n' are returned as-is; special keys are >= 0x100. */
#define KEY_UP   0x100
#define KEY_DOWN 0x101

struct kbd_decoder {
    uint8_t shift;
    uint8_t caps;
    uint8_t extended;   /* previous byte was the 0xE0 prefix */
};

void kbd_decoder_init(struct kbd_decoder *d);
/* Feed one scancode byte. Returns a key code, or 0 if nothing was produced. */
int kbd_decode(struct kbd_decoder *d, uint8_t scancode);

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
