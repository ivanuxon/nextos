/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <stddef.h>

#include "desktop.h"
#include "gfx.h"
#include "input.h"
#include "ports.h"
#include "ps2.h"
#include "serial.h"
#include "shell.h"

#if !defined(__x86_64__) || __SIZEOF_POINTER__ != 8
#error "NextOS requires an x86_64 compiler target"
#endif

/* Filled in by boot.asm from the Multiboot2 framebuffer tag. */
extern volatile uint64_t mb_fb_addr;
extern volatile uint32_t mb_fb_pitch, mb_fb_width, mb_fb_height, mb_fb_bpp, mb_fb_type;

#define MB_FB_TYPE_RGB 1
#define PS2_BURST_MAX  256
#define VGA_TEXT       ((volatile uint16_t *)0xB8000)

static volatile uint32_t *framebuffer;
static uint32_t framebuffer_pitch_px;
static uint32_t framebuffer_pitch_bytes;
static uint32_t framebuffer_bpp;

static struct shell shell;
static struct desktop desktop;
static struct kbd_decoder keyboard;
static struct mouse_decoder mouse;

/* ---- power ---- */

static void shutdown_cpu(void) {
    __asm__ volatile("cli");
    outw(0x604, 0x2000);    /* QEMU (new), Bochs */
    outw(0xB004, 0x2000);   /* QEMU (old), Bochs (old) */
    outw(0x4004, 0x3400);   /* VirtualBox */
    cpu_halt_forever();
}

static void reboot_cpu(void) {
    __asm__ volatile("cli");
    for (unsigned i = 0; i < 100000 && (inb(0x64) & 0x02); i++) { }
    outb(0x64, 0xFE);       /* pulse the CPU reset line via the keyboard controller */
    cpu_halt_forever();
}

static void render(void) {
    desktop_draw(&desktop, &shell);
    if (framebuffer_bpp == 24)
        gfx_present24((volatile uint8_t *)framebuffer, framebuffer_pitch_bytes);
    else
        gfx_present(framebuffer, framebuffer_pitch_px);
}

/* ---- boot-time checks ---- */

/* Last-resort error: serial + a red banner in VGA text memory, then halt. */
static void fatal(const char *serial_msg, const char *vga_msg) {
    serial_text(serial_msg);
    for (unsigned i = 0; vga_msg[i] && i < 80; i++)
        VGA_TEXT[i] = (uint16_t)(0x4F00u | (uint8_t)vga_msg[i]);
    cpu_halt_forever();
}

static int framebuffer_valid(uint64_t addr, uint32_t w, uint32_t h, uint32_t pitch,
                             uint32_t bpp, uint32_t type) {
    /* The bootstrap identity-maps the first 4 GiB. Keep framebuffer there. */
    if (addr == 0 || addr >= 0x100000000ull) return 0;
    if (w < 320 || h < 200 || w > 1920 || h > 1080) return 0;
    if ((bpp != 32 && bpp != 24) || type != MB_FB_TYPE_RGB) return 0;
    if ((uint64_t)pitch < (uint64_t)w * (bpp / 8u)) return 0;
    if (bpp == 32 && (pitch & 3u)) return 0;
    if ((uint64_t)pitch * h > 0x100000000ull - addr) return 0;
    return 1;
}

static void handle_action(enum shell_action action) {
    if (action == SHELL_ACTION_POWEROFF) { render(); shutdown_cpu(); }
    if (action == SHELL_ACTION_REBOOT)   { render(); reboot_cpu(); }
}

void kernel_main(void) {
    serial_init();
    serial_text("\r\nGARMONY: kernel_main reached (x86_64).\r\n");

    uint64_t addr = mb_fb_addr;
    uint32_t w = mb_fb_width, h = mb_fb_height, pitch = mb_fb_pitch;
    uint32_t bpp = mb_fb_bpp, type = mb_fb_type;

    serial_text("FB address="); serial_hex(addr); serial_text("\r\n");
    serial_text("FB width=");   serial_dec(w);
    serial_text(" height=");    serial_dec(h);
    serial_text(" pitch=");     serial_dec(pitch);
    serial_text(" bpp=");       serial_dec(bpp);
    serial_text(" type=");      serial_dec(type);
    serial_text("\r\n");

    if (!framebuffer_valid(addr, w, h, pitch, bpp, type)) {
        serial_text("FB validation failed: addr/range, dimensions, pitch, bpp or type.\r\n");
        fatal("GARMONY ERROR: framebuffer validation failed. HALT.\r\n",
              "NextOS: framebuffer invalid; serial log has details");
    }
    if (!gfx_init(w, h))
        fatal("GARMONY ERROR: screen larger than the back buffer. HALT.\r\n",
              "Garmony: screen resolution too large");

    serial_text("GARMONY: framebuffer accepted; drawing desktop.\r\n");
    framebuffer = (volatile uint32_t *)(uintptr_t)addr;
    framebuffer_bpp = bpp;
    framebuffer_pitch_bytes = pitch;
    framebuffer_pitch_px = pitch / 4;

    shell_init(&shell);
    shell_print(&shell, "Welcome to NextOS.");
    shell_print(&shell, "NextOS x86_64 kernel started.");
    shell_print(&shell, "Framebuffer: Multiboot2 32-bit RGB.");
    shell_print(&shell, "Desktop: menu, icons and system monitor.");
    shell_print(&shell, "Type HELP; UP/DOWN recalls previous commands.");

    kbd_decoder_init(&keyboard);
    mouse_decoder_init(&mouse);
    desktop_init(&desktop);
    ps2_init();
    render();

    for (;;) {
        int dirty = 0;
        enum shell_action action = SHELL_ACTION_NONE;
        uint8_t byte;
        enum ps2_source src;

        /* Drain what is pending (bounded, to stay responsive), then redraw once. */
        for (unsigned n = 0; n < PS2_BURST_MAX && (src = ps2_read(&byte)) != PS2_NONE; n++) {
            if (src == PS2_KEYBOARD) {
                int key = kbd_decode(&keyboard, byte);
                if (key) {
                    enum shell_action a = shell_key(&shell, key);
                    if (a != SHELL_ACTION_NONE) action = a;
                    dirty = 1;
                }
            } else {
                struct mouse_event ev;
                if (mouse_decode(&mouse, byte, &ev)) {
                    enum shell_action a = desktop_mouse(&desktop, &shell, &ev);
                    if (a != SHELL_ACTION_NONE) action = a;
                    dirty = 1;
                }
            }
        }

        if (dirty) render();
        handle_action(action);
        if (!dirty) cpu_relax();
    }
}
