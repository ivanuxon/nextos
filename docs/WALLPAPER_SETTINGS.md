# NXOS wallpaper selection

NXOS includes two offline desktop wallpapers:

- `media/wallpaper.jpg` — bundled default wallpaper.
- `media/custom-wallpaper.webp` — the additional wallpaper supplied for this build.

`tools/gen_wallpaper.py` converts both sources to 640x360 RGB pixel headers:
`kernel/wallpaper_data.h` and `kernel/wallpaper_custom_data.h`. The runtime
selector in `kernel/wallpaper.c` exposes the selected pixel buffer to the
desktop renderer.

Open **Settings → Personalization → Desktop Wallpaper** and choose either
preview. The desktop updates immediately. The selected choice is currently
held in RAM and resets to the default on reboot; persistent user preferences
will be stored once NXOS has persistent writable storage rather than the
current RAM-backed VFS.
