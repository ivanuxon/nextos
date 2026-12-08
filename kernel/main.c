/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <stddef.h>

#include "desktop.h"
#include "n11.h"
#include "nwm.h"
#include "nxusr.h"
#include "nap_n11.h"
#include "gfx.h"
#include "input.h"
#include "ports.h"
#include "pci.h"
#include "ps2.h"
#include "serial.h"
#include "xhci.h"
#include "usb_hid.h"
#include "nap_apps.h"
#include "shell.h"
#include "acpi.h"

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
static struct xhci_status xhci;
static uint32_t usb_poll_divider;

/* ---- power ---- */

static void shutdown_cpu(void) {
    serial_text("NextOS: ACPI S5 shutdown requested.\\r\\n");
    if (acpi_poweroff()) {
        /* Hardware should power off. If firmware ignores S5, fall through
           to the emulator-compatible shutdown ports below. */
        for (volatile unsigned i=0; i<2000000u; ++i) __asm__ volatile("pause");
    }
    __asm__ volatile("cli");
    outw(0x604, 0x2000);    /* QEMU / Bochs ACPI shutdown */
    outw(0xB004, 0x2000);   /* legacy Bochs */
    outw(0x4004, 0x3400);   /* VirtualBox */
    serial_text("NextOS: poweroff command sent; platform did not power off.\\r\\n");
    cpu_halt_forever();
}

static void reboot_cpu(void) {
    __asm__ volatile("cli");
    for (unsigned i = 0; i < 100000 && (inb(0x64) & 0x02); i++) { }
    outb(0x64, 0xFE);       /* pulse the CPU reset line via the keyboard controller */
    cpu_halt_forever();
}

static void render(void) {
    nxusr_render(&desktop, &shell);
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
    if (w < 320 || h < 200 || w > 2560 || h > 1440) return 0;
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

static enum shell_action dispatch_key(int key) {
    if (key == KEY_LAYOUT_TOGGLE) {
        kbd_toggle_layout(&keyboard);
        shell_print(&shell, kbd_is_russian(&keyboard) ? "Раскладка: РУССКАЯ" : "Раскладка: АНГЛИЙСКАЯ");
        return SHELL_ACTION_NONE;
    }
    if (nap_apps_handle_key(key)) {
        return SHELL_ACTION_NONE;
    }
    return shell_key(&shell, key);
}

void kernel_main(void) {
    serial_init();
    serial_text("\r\nNextOS: kernel_main reached (x86_64).\r\n");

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
        fatal("NextOS ERROR: framebuffer validation failed. HALT.\r\n",
              "NextOS: framebuffer invalid; serial log has details");
    }
    if (!gfx_init(w, h))
        fatal("NextOS ERROR: screen larger than the back buffer. HALT.\r\n",
              "NextOS: screen resolution too large");

    serial_text("NextOS: framebuffer accepted; drawing desktop.\r\n");
    framebuffer = (volatile uint32_t *)(uintptr_t)addr;
    framebuffer_bpp = bpp;
    framebuffer_pitch_bytes = pitch;
    framebuffer_pitch_px = pitch / 4;

    shell_init(&shell);
    nap_apps_init();
    nap_apps_bind_shell(&shell);
    shell_print(&shell, "Добро пожаловать в NextOS.");
    shell_print(&shell, "Ядро NextOS x86_64 запущено.");
    shell_print(&shell, "Графика: Multiboot2 RGB.");
    shell_print(&shell, "Рабочий стол: меню, значки и монитор системы.");
    shell_print(&shell, "Команды: HELP; история команд: стрелки ВВЕРХ/ВНИЗ.");

    kbd_decoder_init(&keyboard);
    mouse_decoder_init(&mouse);
    n11_init();
    nwm_init();
    nxusr_init(&desktop);
    nap_n11_init();
    ps2_init();
    usb_hid_init();
    (void)acpi_init();

    /* Hardware inventory: discover USB host controllers before USB HID work. */
    struct pci_device usb_controllers[PCI_MAX_USB_CONTROLLERS];
    unsigned usb_count = pci_scan_usb(usb_controllers, PCI_MAX_USB_CONTROLLERS);
    serial_text("NextOS: PCI USB controllers discovered: ");
    serial_dec(usb_count);
    serial_text("\r\n");
    for (unsigned i = 0; i < usb_count && i < PCI_MAX_USB_CONTROLLERS; ++i) {
        serial_text("  USB "); serial_text(pci_usb_type(usb_controllers[i].prog_if));
        serial_text(" PCI "); serial_hex(((uint64_t)usb_controllers[i].bus << 16) |
                    ((uint64_t)usb_controllers[i].slot << 8) | usb_controllers[i].function);
        serial_text(" vendor="); serial_hex(usb_controllers[i].vendor_id);
        serial_text(" device="); serial_hex(usb_controllers[i].device_id);
        serial_text("\r\n");
    }
    if (usb_count == 0) serial_text("NextOS: no PCI USB host controller found.\r\n");
    if (xhci_init(&xhci)) {
        xhci_poll_ports(&xhci);
        usb_hid_enumerate();
        serial_text("NextOS: xHCI + USB HID initialized.\r\n");
    } else {
        serial_text("NextOS: xHCI unavailable; PS/2 input remains active.\r\n");
    }
    render();

    for (;;) {
        if (++usb_poll_divider >= 10000u) {
            usb_poll_divider = 0;
            xhci_poll_ports(&xhci);
            usb_hid_enumerate();
        }
        int dirty = 0;
        enum shell_action action = SHELL_ACTION_NONE;
        uint8_t byte;
        enum ps2_source src;

        /* Drain pending PS/2 bytes first */
        for (unsigned n = 0; n < PS2_BURST_MAX && (src = ps2_read(&byte)) != PS2_NONE; n++) {
            if (src == PS2_KEYBOARD) {
                int key = kbd_decode(&keyboard, byte);
                if (key) {
                    enum shell_action a = dispatch_key(key);
                    if (a != SHELL_ACTION_NONE) action = a;
                    dirty = 1;
                }
            } else {
                struct mouse_event ev;
                if (mouse_decode(&mouse, byte, &ev)) {
                    enum shell_action a = nxusr_pointer(&desktop, &shell, &ev);
                    if (a != SHELL_ACTION_NONE) action = a;
                    dirty = 1;
                }
            }
        }

        /* Poll USB HID keyboard and mouse */
        int usb_key = 0;
        while (usb_hid_poll_key(&usb_key)) {
            usb_key = (usb_key == KEY_LAYOUT_TOGGLE) ? usb_key : kbd_translate_ascii(&keyboard, usb_key);
            enum shell_action a = dispatch_key(usb_key);
            if (a != SHELL_ACTION_NONE) action = a;
            dirty = 1;
        }

        struct mouse_event usb_mouse_ev;
        while (usb_hid_poll_mouse(&usb_mouse_ev)) {
            enum shell_action a = nxusr_pointer(&desktop, &shell, &usb_mouse_ev);
            if (a != SHELL_ACTION_NONE) action = a;
            dirty = 1;
        }

        if (dirty) render();
        handle_action(action);
        if (!dirty) cpu_relax();
    }
}
