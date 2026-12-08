# NXOS graphical shell architecture

## Component boundaries

- **N11 (Next 11)** is the versioned display-server protocol. It owns client
  registration, surface descriptors, surface damage notifications and per-client
  event queues. Clients own their pixel buffers; N11 validates dimensions,
  stride, ownership and lifecycle.
- **NWM (NextWindowManager)** owns window identity, geometry, visibility,
  focus, stacking order, pointer move/resize gestures and surface composition.
  Applications do not decide their screen coordinates.
- **NXUSR (Next User Space)** owns the desktop experience: wallpaper, desktop
  icons, Start menu, taskbar and shell-level actions. It routes global shell
  controls before forwarding pointer input to the focused application.

## Current kernel integration boundary

The current NXOS boot path is a single x86_64 kernel execution environment.
It does not yet have process isolation, ring-3 application processes, a scheduler,
virtual memory spaces or a general IPC transport. Therefore this release
implements N11 as an in-kernel protocol/API with client-owned surfaces and
queues, not as a separate protected user-space server process. NWM and NXUSR
are separate modules with explicit interfaces and can later move behind IPC
without changing the public surface/event model.

The existing NAP applications still use the legacy GUI drawing context. The
new N11/NWM surface path is available and tested, but converting every NAP
application to independently allocated N11 surfaces is a subsequent migration
step. The legacy desktop is now entered through NXUSR, keeping the visible
shell stable during that migration.

## Pointer routing

NXUSR global controls (Start, menu rows, taskbar and quick-launch buttons) are
handled before forwarding pointer events to an active NAP application. This
fixes the Start button becoming unreachable whenever an application was open.


## NAP surface migration

See `N11_NAP_SURFACE_MIGRATION.md`. The active NAP app is now drawn into an N11-owned surface descriptor and presented through NWM composition. Input and geometry remain on the compatibility path for this first migration phase.


## Multi-window NAP support

The app manager now keeps multiple built-in apps running simultaneously. NWM owns focus, Z-order, dragging and resizing; each running app receives a separate N11 surface and window binding. See `N11_NAP_SURFACE_MIGRATION.md`.
