/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_SERIAL_H
#define NEXTOS_SERIAL_H

#include <stdint.h>

/* COM1 diagnostics (115200 8N1). Capture with: qemu -serial stdio */
void serial_init(void);
void serial_text(const char *s);
void serial_hex(uint64_t value);
void serial_dec(uint32_t value);

#endif
