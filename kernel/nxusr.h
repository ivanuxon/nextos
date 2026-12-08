/* SPDX-License-Identifier: MIT */
#ifndef NXOS_NXUSR_H
#define NXOS_NXUSR_H
#include "desktop.h"
/* NXUSR is the interactive user shell: wallpaper, desktop, taskbar and Start. */
void nxusr_init(struct desktop *desktop);
enum shell_action nxusr_pointer(struct desktop *desktop,struct shell *shell,
                                const struct mouse_event *event);
void nxusr_render(const struct desktop *desktop,const struct shell *shell);
#endif
