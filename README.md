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
- **Input support** — PS/2 and experimental USB xHCI / USB HID input paths, with English/Russian keyboard layouts (Alt+Shift).
- **Russian localization** — UTF-8 text rendering with a bundled 8x12 Cyrillic bitmap font; the shell accepts Russian input and desktop/NAP labels are localized.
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

## Keyboard layouts

The PS/2 and USB HID keyboard paths support English (US QWERTY) and Russian (ЙЦУКЕН). Press **Alt+Shift** to switch layouts. The initial layout is Russian. The canonical command names remain English, but common Russian aliases are also accepted: `СПРАВКА`, `ОЧИСТИТЬ`, `СПИСОК`, `ФАЙЛЫ`, `ПЕРЕЙТИ`, `ПОКАЗАТЬ`, `СОЗДАТЬ_КАТАЛОГ`, `СОЗДАТЬ_ФАЙЛ`, `ЗАПИСАТЬ`, `УДАЛИТЬ`, `ПРИЛОЖЕНИЯ`, `ЗАПУСТИТЬ`, `ВЫКЛЮЧИТЬ`, and `ПЕРЕЗАГРУЗИТЬ`.

The current renderer supports ASCII and the Cyrillic Unicode block U+0400..U+04FF. This is a bitmap-font implementation; complex-script shaping and general Unicode font fallback are not implemented. The bundled Cyrillic bitmap data is derived from DejaVu Sans Mono; its license is in `LICENSES/DejaVu-Fonts-LICENSE.txt`.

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
| `kernel/gfx.c`, `kernel/gfx.h`, `kernel/cyrillic_font.h` | Back-buffered software renderer (up to 1920x1080), 5x7 Latin and 8x12 Cyrillic bitmap fonts, UTF-8 text rendering |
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
| `docs/LOCALIZATION.md` | Russian keyboard, UTF-8 renderer and localization coverage/limits |
| `docs/ROADMAP_300K.md` | Long-term subsystem roadmap for the 300K source target |

Pure logic, VFS, NAP parsing, shell, GUI, and rendering components have host-side tests. Hardware I/O, GRUB framebuffer modes, PS/2, and xHCI/USB HID require a real x86 environment or emulator.

## Status & Known Limitations

NextOS is under active development. Interfaces, file layouts, and subsystems may change.

- **Graphical NAP apps:** Built-in `calc`, `notes` (with `/documents/Welcome.txt` VFS save/load), and `napmgr` windows are wired into the desktop, taskbar, and `RUN` command (`ESC` or the window close button returns to the desktop).
- **Wallpaper & desktop UI:** Wallpaper is generated from `media/wallpaper.jpg` at build time, with custom icon art, clipped labels on narrow resolutions, and taskbar buttons for `МЕНЮ`, `ТЕРМИНАЛ`, active apps, `КАЛЬК`, and `ЗАМЕТКИ`.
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

## Bilingual GUI

NextOS includes Russian and English UI strings, a live language selector in Settings, and additional built-in GUI NAP apps. See [docs/BILINGUAL_GUI.md](docs/BILINGUAL_GUI.md) for supported features and current limitations.


## Latest GUI and USB HID maintenance

The Start menu now lists all built-in NAP applications, desktop shortcuts use
separate icon artwork, and desktop pointer presses are dispatched once to avoid
duplicate GUI activation. Settings, System Information and Calendar now satisfy
the NAP application event-callback ABI and can be launched normally.

USB HID probing retries after failed descriptor/endpoint setup and boot mice use
the standard three-byte input report. See `docs/RELEASE_NOTES_GUI_USB.md` for
the current driver support boundary and remaining hardware validation.


## ACPI / window / display update

See `docs/ACPI_WINDOW_RESOLUTION.md` for ACPI S5 shutdown support, movable and resizable terminal/NAP windows, and expanded GRUB framebuffer modes.


## N11 / NWM / NXUSR graphical architecture

See `docs/N11_NWM_NXUSR.md`. The display protocol, window manager and user shell are now separate modules. Start/taskbar events are routed before active NAP application input.


## NAP / N11 surface migration

The active built-in NAP application is rendered into an off-screen N11 surface and composited by NWM. See `docs/N11_NAP_SURFACE_MIGRATION.md` for current boundaries and remaining work.


## Multi-window desktop

NXOS now supports up to six simultaneously running built-in NAP applications, each with its own N11 surface and NWM window. NWM handles focus, Z-order, title-bar dragging and bottom-right resizing. See `docs/NWM_MULTI_WINDOW.md` for controls and current limitations.


## Desktop wallpaper

Settings now includes a Personalization section with two bundled offline wallpapers: the original `media/wallpaper.jpg` default and the supplied `media/custom-wallpaper.webp`. Both are previewed in Settings and can be selected immediately. See `docs/WALLPAPER_SETTINGS.md`.
