# NextOS SDK (early native API)

The current SDK surface is the public headers in `kernel/`:

- `gfx.h`: low-level drawing primitives (normally avoid these in applications)
- `gui.h`: windows, labels, buttons, text fields and GUI colors
- `app.h`: application descriptor and event callbacks

A native application exports a `const struct nextos_app` descriptor. It provides
`start`, `stop`, `event` and `draw` callbacks and declares
`NEXTOS_APP_ABI_VERSION`. See `examples/hello_gui.c`.

## Important current limitation

This is the first **in-kernel native application ABI prototype**. Application
modules are currently linked into the kernel; there is not yet a user-mode
loader, process isolation, dynamic linking, NAP binary installation or NAPI.
Do not treat this ABI as a stable binary compatibility promise yet.

The planned next stages are a syscall boundary and user-mode process model,
then a documented SDK build toolchain and NAP package manifest integration.
