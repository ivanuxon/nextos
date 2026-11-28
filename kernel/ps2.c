/* SPDX-License-Identifier: MIT */
#include "ps2.h"
#include "ports.h"

#define PS2_DATA        0x60
#define PS2_STATUS_CMD  0x64

#define ST_OUT_FULL     0x01   /* data waiting for us */
#define ST_IN_FULL      0x02   /* controller still busy with our last write */
#define ST_AUX          0x20   /* waiting byte came from the mouse */

#define CMD_READ_CONFIG   0x20
#define CMD_WRITE_CONFIG  0x60
#define CMD_ENABLE_AUX    0xA8
#define CMD_ENABLE_KBD    0xAE
#define CMD_WRITE_AUX     0xD4

#define CFG_IRQ_KBD       0x01
#define CFG_IRQ_AUX       0x02
#define CFG_KBD_CLK_OFF   0x10

#define MOUSE_SET_DEFAULTS 0xF6
#define MOUSE_ENABLE_DATA  0xF4

#define SPIN_LIMIT 100000u

static void wait_write_ready(void) {
    for (unsigned i = 0; i < SPIN_LIMIT; i++)
        if (!(inb(PS2_STATUS_CMD) & ST_IN_FULL)) return;
}

static void wait_read_ready(void) {
    for (unsigned i = 0; i < SPIN_LIMIT; i++)
        if (inb(PS2_STATUS_CMD) & ST_OUT_FULL) return;
}

static void controller_command(uint8_t cmd) {
    wait_write_ready();
    outb(PS2_STATUS_CMD, cmd);
}

static void data_write(uint8_t value) {
    wait_write_ready();
    outb(PS2_DATA, value);
}

static uint8_t config_read(void) {
    controller_command(CMD_READ_CONFIG);
    wait_read_ready();
    return inb(PS2_DATA);
}

static void config_write(uint8_t cfg) {
    controller_command(CMD_WRITE_CONFIG);
    data_write(cfg);
}

static void mouse_command(uint8_t value) {
    controller_command(CMD_WRITE_AUX);
    data_write(value);
    wait_read_ready();
    (void)inb(PS2_DATA);    /* ACK (0xFA) */
}

static void flush_output(void) {
    for (unsigned i = 0; i < 16 && (inb(PS2_STATUS_CMD) & ST_OUT_FULL); i++)
        (void)inb(PS2_DATA);
}

void ps2_init(void) {
    flush_output();     /* drop anything the bootloader left behind */

    controller_command(CMD_ENABLE_KBD);
    uint8_t cfg = config_read();
    cfg = (uint8_t)((cfg | CFG_IRQ_KBD) & ~CFG_KBD_CLK_OFF);
    config_write(cfg);

    controller_command(CMD_ENABLE_AUX);
    cfg = config_read();
    cfg = (uint8_t)(cfg | CFG_IRQ_AUX);
    config_write(cfg);

    mouse_command(MOUSE_SET_DEFAULTS);
    mouse_command(MOUSE_ENABLE_DATA);
}

enum ps2_source ps2_read(uint8_t *byte) {
    uint8_t status = inb(PS2_STATUS_CMD);   /* read once: a second read could race */
    if (!(status & ST_OUT_FULL)) return PS2_NONE;
    *byte = inb(PS2_DATA);
    return (status & ST_AUX) ? PS2_MOUSE : PS2_KEYBOARD;
}
