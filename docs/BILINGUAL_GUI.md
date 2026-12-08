# NextOS bilingual GUI

## Languages
- Russian (RU) is the default UI language.
- English (EN) is selectable in the Settings NAP application.
- Switching takes effect immediately; no reboot is required.
- The keyboard layout remains independently switchable with Alt+Shift.

## Built-in GUI NAP applications
- Calculator (`calc`)
- Notes (`notes`)
- NAP Package Manager (`napmgr`)
- Settings (`settings`) — runtime RU/EN selector and GRUB framebuffer information
- File Manager (`files`) — reads the current RAM-backed VFS directory
- System Information (`sysinfo`)
- Calendar (`calendar`) — visual demonstration/planner grid

## Resolution adaptation
The desktop reads `gfx_width()` and `gfx_height()`, which are initialized from the Multiboot2 framebuffer tag populated by GRUB. Desktop windows are centered and clamped to the available framebuffer, icon layout changes to a compact two-column arrangement on shorter displays, and taskbar/menu geometry contracts on narrow/short displays. The framebuffer renderer currently supports up to 1920x1080.

## Limitations
- Language selection is runtime-only. The current VFS is RAM-backed and there is no nonvolatile configuration store yet, so the selected language resets to Russian on reboot.
- The Calendar is a visual planner mock-up, not a date/time service.
- The File Manager currently lists VFS entries and supports Backspace to move to a parent directory; file opening and mouse-driven navigation are future work.
- GRUB can only pass a framebuffer mode that its video driver and the virtual/physical graphics adapter support.
