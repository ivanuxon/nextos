/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_PS2_H
#define NEXTOS_PS2_H

#include <stdint.h>

enum ps2_source { PS2_NONE = 0, PS2_KEYBOARD, PS2_MOUSE };

/* Initialise the i8042 controller, the keyboard and the mouse (polling mode). */
void ps2_init(void);

/* Non-blocking read of one pending byte. Returns where it came from. */
enum ps2_source ps2_read(uint8_t *byte);

#endif
