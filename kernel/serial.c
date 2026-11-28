/* SPDX-License-Identifier: MIT */
#include "serial.h"
#include "ports.h"

#define COM1          0x3F8
#define COM1_IER      (COM1 + 1)
#define COM1_FCR      (COM1 + 2)
#define COM1_LCR      (COM1 + 3)
#define COM1_MCR      (COM1 + 4)
#define COM1_LSR      (COM1 + 5)
#define LSR_TX_EMPTY  0x20
#define TX_SPIN_LIMIT 100000u

void serial_init(void) {
    outb(COM1_IER, 0x00);   /* no interrupts */
    outb(COM1_LCR, 0x80);   /* DLAB on */
    outb(COM1 + 0, 0x01);   /* divisor low  (115200 baud) */
    outb(COM1 + 1, 0x00);   /* divisor high */
    outb(COM1_LCR, 0x03);   /* 8 data bits, no parity, 1 stop bit */
    outb(COM1_FCR, 0xC7);   /* enable and clear FIFOs */
    outb(COM1_MCR, 0x0B);   /* DTR, RTS, OUT2 */
}

static void serial_char(char c) {
    for (unsigned n = 0; n < TX_SPIN_LIMIT; n++)
        if (inb(COM1_LSR) & LSR_TX_EMPTY) break;
    outb(COM1, (uint8_t)c);
}

void serial_text(const char *s) {
    while (*s) serial_char(*s++);
}

void serial_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    serial_text("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
        serial_char(digits[(value >> shift) & 0xF]);
}

void serial_dec(uint32_t value) {
    char buf[10];
    unsigned n = 0;
    if (value == 0) { serial_char('0'); return; }
    while (value && n < sizeof buf) { buf[n++] = (char)('0' + value % 10); value /= 10; }
    while (n) serial_char(buf[--n]);
}
