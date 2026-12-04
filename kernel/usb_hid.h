/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_USB_HID_H
#define NEXTOS_USB_HID_H

#include "desktop.h"
#include <stdint.h>

void usb_hid_init(void);

/* Enumerate any newly addressed xHCI devices and arm HID keyboard/mouse endpoints. */
void usb_hid_enumerate(void);

/* Poll USB HID devices for key presses and mouse events.
 * out_key: non-zero ASCII / key code compatible with shell_key (returns 1 if produced).
 * out_mouse: filled when a mouse move/button event occurs (returns 1 if produced). */
int usb_hid_poll_key(int *out_key);
int usb_hid_poll_mouse(struct mouse_event *out_ev);

#endif
