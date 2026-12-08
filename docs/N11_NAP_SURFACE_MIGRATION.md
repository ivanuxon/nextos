# NAP surface migration: phase 1

## What changed

The active built-in NAP application is now rendered into a dedicated transparent
off-screen pixel buffer. The buffer is registered as an N11 surface owned by an
N11 client named after the active application. NWM receives a window descriptor
for the app's current geometry and composites the surface over the NXUSR desktop.
The legacy NAP renderer is redirected through the gfx render-target API, so its
drawing calls no longer write directly into the desktop framebuffer.

NWM supports a source rectangle for a surface. This lets the adapter expose the
full-display legacy drawing target while the compositor copies only the
application's actual window rectangle. This is a migration bridge: it preserves
existing NAP drawing code while moving presentation and composition behind N11
and NWM.

## Current limitations

- The existing built-in NAP registry still has one active app at a time.
- NAP mouse and keyboard events still use the legacy in-kernel app event API.
- Legacy app code still calculates its own window geometry; the adapter mirrors
  that geometry into NWM. NWM is not yet the sole authority for geometry.
- N11/NWM/NXUSR still execute in kernel space. There is no process isolation or
  IPC transport yet.
- Surface buffers are statically reserved for the maximum framebuffer size.
  This is intentionally simple for the current freestanding kernel and should
  be replaced by kernel memory allocation before supporting many simultaneous
  app surfaces.

## Next migration steps

1. Move pointer and keyboard delivery fully through N11 event queues.
2. Make NWM the sole authority for window geometry and configure events.
3. Give each NAP client its own surface allocation and lifecycle.
4. Add process/address-space support and an IPC transport.
5. Move NWM and NXUSR into protected user-space processes.


## Multi-window phase

The application registry now distinguishes registered applications from running
instances. Built-in applications can remain running simultaneously; selecting
one changes keyboard focus without stopping the others. NAP/N11 keeps a compact
surface and NWM window per running app (up to six built-in windows). NWM owns
window focus, stacking order, pointer hit-testing, title dragging and bottom-
right resize gestures. The legacy NAP renderer is drawn into a shared scratch
buffer and the individual window rectangle is copied into that app's private
surface. This is a compatibility bridge, not yet process isolation.
