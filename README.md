# NextOS

_full vibecode, lmao_

**A next-generation operating system built from scratch.**

NextOS is an independent operating system project written in C and x86-64 Assembly, targeting the x86-64 architecture. Its goal is to build an operating system from the ground up, with its own kernel, system components, graphical environment, virtual file system, and package ecosystem.

---

## About

NextOS is an attempt to create a standalone operating system with its own architecture, core components, and development direction.

The project focuses on building the foundations of a modern operating system, including low-level hardware interaction, kernel development, software graphics, input handling, a VFS/shell layer, and a native application package format (`NAP`).

## Goals

- **Independent kernel** — developing the core of NextOS from scratch.
- **x86-64 support** — targeting x86-64 systems with Multiboot2 boot flow.
- **Native graphics** — back-buffered software renderer, desktop environment, wallpaper support, and taskbar/icons.
- **Graphical NAP apps** — native applications (`calc`, `notes`, `napmgr`) integrated with the GUI toolkit and VFS.
- **Input support** — PS/2 and experimental USB xHCI / USB HID input paths.
- **NAP** — Next Application Package format (manifest parser, validator, and built-in GUI/shell tooling; see `nap/FORMAT.md`).
- **Virtual File System (VFS)** — in-kernel VFS with shell commands (`LS`, `CD`, `CAT`, `WRITE`, `MKDIR`, `TOUCH`, `RM`).
- **Extensibility** — a modular system ready for future components (including planned Russian-language IDE tooling).

## Technology

| Component | Technology |
|---|---|
| Kernel & system code | C (freestanding) + x86-64 Assembly (NASM) |
| Architecture | x86-64 (System V ABI, Multiboot2) |
| Package format | NAP (`NAP1` manifest) |
| Graphics | Software framebuffer renderer + native GUI widgets |
| Build & test | GNU Make, GCC, NASM, GRUB, QEMU, ASan/UBSan host tests |

## Building

Requirements: `gcc`, `nasm`, `ld` (binutils), `grub-mkrescue` (with `xorriso` and `grub-pc-bin`), `python3` (with `Pillow` optional for wallpaper conversion), and `qemu-system-x86_64` to run the ISO.

```sh
make            # build build/nextos.iso (and generate wallpaper_data.h)
make run        # boot it in QEMU (serial output on stdio)
make run-serial # same, headless
make test       # host-side unit tests (ASan + UBSan), no emulator needed
make check      # build the kernel, run tests, verify the Multiboot2 header
make clean
```

On Debian/Ubuntu:

```sh
sudo apt install build-essential nasm grub-pc-bin grub-common xorriso mtools qemu-system-x86 python3-pil
```

## Source layout

| Path | What it is |
|---|---|
| `kernel/boot.asm` | Multiboot2 entry, 32-bit to long mode switch, identity paging |
| `kernel/main.c` | `kernel_main`: framebuffer checks, main event loop, input dispatch, power control |
| `kernel/desktop.c` | Desktop wallpaper, icons, taskbar, start menu, terminal/monitor/NAP window flow |
| `kernel/nap_apps.c`, `kernel/nap_apps.h` | Built-in graphical NAP apps (`calc`, `notes`, `napmgr`) with VFS integration |
| `kernel/gfx.c`, `kernel/gfx.h` | Back-buffered software renderer (up to 1920x1080) and 5x7 bitmap font |
| `kernel/gui.c`, `kernel/gui.h` | Native GUI toolkit: windows, labels, buttons, text fields, separators |
| `kernel/app.c`, `kernel/app.h` | Native application descriptor, registry, and event/draw callback ABI |
| `kernel/nap.c`, `kernel/nap.h` | `NAP1` manifest parser and validator |
| `kernel/vfs.c`, `kernel/vfs.h` | Virtual File System layer |
| `kernel/shell.c`, `kernel/shell.h` | Interactive command shell, line editing, history, VFS and NAP commands |
| `kernel/input.c`, `kernel/input.h` | PS/2 keyboard and mouse byte-stream decoders |
| `kernel/ps2.c`, `kernel/serial.c`, `kernel/ports.h` | Hardware access (i8042 PS/2 controller, COM1 serial, PCI port I/O) |
| `kernel/pci.c`, `kernel/xhci.c`, `kernel/usb_hid.c` | PCI scanning and experimental USB xHCI / USB HID bring-up |
| `tools/gen_wallpaper.py` | Converts `media/wallpaper.jpg` into `kernel/wallpaper_data.h` |
| `tests/` | Host-side unit tests (`make test`); `tools/` also has the Multiboot2 checker |
| `sdk/README.md` | Early SDK/API notes and current limitations |

Pure logic, VFS, NAP parsing, shell, GUI, and rendering components have host-side tests. Hardware I/O, GRUB framebuffer modes, PS/2, and xHCI/USB HID require a real x86 environment or emulator.

## Status & Known Limitations

NextOS is under active development. Interfaces, file layouts, and subsystems may change.

- **Graphical NAP apps:** Built-in `calc`, `notes` (with `/documents/Welcome.txt` VFS save/load), and `napmgr` windows are wired into the desktop, taskbar, and `RUN` command (`ESC` or the window close button returns to the desktop).
- **Wallpaper & desktop UI:** Wallpaper is generated from `media/wallpaper.jpg` at build time, with custom icon art, clipped labels on narrow resolutions, and taskbar buttons for `MENU`, `TERMINAL`, active apps, `CALC`, and `NOTES`.
- **Mouse / USB HID:** Mouse input is currently experimental/incomplete in some setups (PS/2 decoding and xHCI/USB HID bring-up are still evolving; verify serial logs and QEMU USB/PS/2 flags when testing pointer movement and clicks).
- **Planned VFS disk/flash naming:** Support for disk/partition and flash drive naming (`d0_A`, `d0_B`, `f0_A`, `f0` for single-partition flash drives) is planned on top of VFS.
- **No dynamic user-mode ELF/NAP loader yet:** Applications are currently registered in-kernel via the `nextos_app` ABI.

## Contributing

Contributions, suggestions, bug reports, and discussions are welcome.

Before submitting significant changes, please discuss them with the project maintainers.

## License

NextOS is released under the **MIT License**.

See `LICENSE` for the full license text.

---

*NextOS — built from scratch, built to evolve.*
