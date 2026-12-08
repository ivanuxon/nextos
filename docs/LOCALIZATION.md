# NextOS Russian localization

## Current implementation

- The desktop and built-in NAP application labels are localized in Russian.
- The graphics layer decodes UTF-8 and renders ASCII plus Cyrillic U+0400..U+04FF.
- Latin glyphs retain the existing 5x7 bitmap; Cyrillic glyphs use a bundled 8x12 bitmap.
- The initial keyboard layout is Russian ЙЦУКЕН.
- Alt+Shift switches between Russian and English layouts.
- Both the PS/2 set-1 decoder and USB HID keyboard path use the shared layout state.
- The terminal accepts Russian Unicode key events and stores their UTF-8 encoding.
- Backspace removes a complete UTF-8 code point in the terminal and Notes app.
- The shell accepts common Russian aliases while retaining the English command names for compatibility.
- NAP parser diagnostics and built-in application labels/status messages are translated.

## Current limits

- This is a fixed Russian localization, not yet a general locale manager with installable language packs.
- Font coverage is ASCII and U+0400..U+04FF; arbitrary Unicode, emoji, combining marks, complex text shaping, and font fallback are not implemented.
- The terminal command parser accepts Russian aliases in lowercase; full Unicode case folding is not implemented.
- USB HID translation assumes the standard US HID usage mapping as the physical source layout.
- Layout selection is runtime-only and is not persisted across reboots.
- Serial diagnostics and protocol identifiers remain English/ASCII where they are intended for debugging or machine-readable interfaces.

## Build and tests

Run `make test` for host-side tests. Build the bootable ISO with `make`; the ISO build additionally requires NASM, GRUB tools, and xorriso.
