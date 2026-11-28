# NextOS

_full vibecode, lmao_

**A next-generation operating system built from scratch.**

NextOS is an independent operating system project written in C, targeting the x86-64 architecture. Its goal is to build an operating system from the ground up, with its own kernel, system components, graphical environment and package ecosystem.

NextOS is developed as an independent project, without reusing the source code of GarmonyOS.

---

## About

NextOS is an attempt to create a standalone operating system with its own architecture, core components and development direction.

The project focuses on building the foundations of a modern operating system, including low-level hardware interaction, kernel development, graphics, input handling and a native software ecosystem.

## Goals

- **Independent kernel** — developing the core of NextOS from scratch.
- **x86-64 support** — targeting modern x86-64 systems.
- **Native graphics** — developing the foundations of a graphical environment.
- **Input support** — keyboard, mouse and other input devices.
- **NAP** — Next Application Package, the native package format (manifest parser and validator exist; see `nap/FORMAT.md`).
- **System I/O** — foundational input/output functionality.
- **Extensibility** — building a system that can grow with new components and applications.

## Technology

| Component | Technology |
|---|---|
| Kernel & system code | C |
| Architecture | x86-64 |
| Package format | NAP |
| Graphics | Native system graphics |
| Project type | Independent OS |

## Building

Requirements: `gcc`, `nasm`, `ld` (binutils), `grub-mkrescue` (with `xorriso` and `grub-pc-bin`) and, to run it, `qemu-system-x86_64`.

```sh
make            # build build/nextos.iso
make run        # boot it in QEMU (serial output on the terminal)
make run-serial # same, headless
make test       # host-side unit tests (ASan + UBSan), no emulator needed
make check      # build the kernel, run tests, verify the Multiboot2 header
make clean
```

On Debian/Ubuntu: `sudo apt install build-essential nasm grub-pc-bin grub-common xorriso mtools qemu-system-x86`.

## Source layout

| Path | What it is |
|---|---|
| `kernel/boot.asm` | Multiboot2 entry, 32-bit → long mode switch, identity paging |
| `kernel/main.c` | `kernel_main`: framebuffer checks, main event loop, power control |
| `kernel/desktop.c` | Desktop, window, taskbar, start menu, mouse handling |
| `kernel/gfx.c` | Back-buffered software renderer and the 5×7 bitmap font |
| `kernel/shell.c` | Command line: editing, history, commands, scroll-back log |
| `kernel/input.c` | PS/2 keyboard and mouse byte-stream decoders (pure, testable) |
| `kernel/ps2.c`, `serial.c`, `ports.h` | Hardware access (i8042 controller, COM1, port I/O) |
| `kernel/nap.c` | NAP manifest parser and validator |
| `tests/` | Host-side unit tests; `tools/` holds the Multiboot2 header checker |

Everything except `boot.asm`, `main.c`, `ps2.c`, `serial.c` is hardware-independent and is covered by the host tests.

## Status

NextOS is currently under active development. Features, interfaces and system architecture may change significantly.

Some components may be incomplete, experimental or not yet implemented.

## Contributing

Contributions, suggestions, bug reports and discussions are welcome.

Before submitting significant changes, please discuss them with the project maintainers.

## License

NextOS is released under the **MIT License**.

See `LICENSE` for the full license text.

---

*NextOS — built from scratch, built to evolve.*

## Modern desktop update

- Replaced the classic grey/teal beveled UI with a dark, flat blue desktop and accent-color panels.
- Added desktop launcher tiles for File Manager, NAP Center, System Monitor, Calculator and Notes. Several are entry points/prototypes; they are not yet fully interactive apps.
- System Monitor displays live framebuffer resolution and cursor coordinates, shell-buffer capacity, and explicitly reports that RAM/CPU usage is not tracked because the kernel currently has no allocator, scheduler or timer metrics.
- GRUB offers multiple framebuffer modes (640x480 through 1920x1080) plus automatic mode. The framebuffer renderer's maximum buffer was enlarged to 1920x1080.
- The kernel UI and host tests do not imply the ISO has been boot-tested. Building the ISO requires NASM and GRUB tooling.
