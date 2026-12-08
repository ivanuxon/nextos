# NextOS GUI / USB HID fixes

## Desktop and NAP
- The Start menu now exposes Terminal, File Manager, NAP Center, Calculator,
  Notes, Settings, System Information, Calendar, Task Manager and Shutdown.
- Desktop shortcuts have distinct icon artwork and localized RU/EN labels.
- File Manager, Settings, System Information and Calendar launch through the
  same NAP application registry as Calculator and Notes.
- View-only NAP apps now provide the event callback required by the app ABI.
- Mouse press events are delivered once. Previously a press could be delivered
  both by the desktop motion path and the click path, activating a GUI control
  twice and causing re-entrant app transitions.
- Desktop shortcuts use a two-column layout when there is room. At low
  resolutions only shortcuts that fit are displayed; the Start menu remains
  the entry point for every built-in app.
- The Start menu switches to a two-column compact layout below 320 pixels high.

## USB HID mouse
- The xHCI HID probe no longer permanently marks a slot as probed before
  descriptor/configuration transfers succeed. Failed HID endpoint setup is
  retried on later enumeration passes.
- Boot-protocol mouse input is configured for the standard 3-byte report
  (buttons, relative X, relative Y), avoiding a request for a fourth byte that
  many basic mice do not send.
- Mouse reports are routed through the existing desktop pointer/event path.

## Current support boundary
The USB driver currently supports USB HID **Boot Protocol** mice and keyboards.
It does not yet parse arbitrary HID Report Descriptors for gaming mice,
vendor-specific devices, extra buttons, or wheel axes. Those require a generic
HID report-descriptor parser and per-interface endpoint state. xHCI hardware
and real USB devices still need runtime validation on the target machine.
