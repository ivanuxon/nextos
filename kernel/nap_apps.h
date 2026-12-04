/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_NAP_APPS_H
#define NEXTOS_NAP_APPS_H

#include "app.h"
#include "shell.h"

/* Register built-in graphical NAP applications (calc, notes, napmgr). */
void nap_apps_init(void);

/* Bind the shell instance so NAP apps (e.g. Notes / NAP Manager) can log or read cwd. */
void nap_apps_bind_shell(struct shell *sh);

/* Draw the currently active graphical NAP application window. */
void nap_apps_draw_active(void);

/* Dispatch mouse move/down/up or key event to the active NAP app.
 * Returns 1 if the app handled/consumed the event, 0 otherwise. */
int nap_apps_handle_mouse(int x, int y, int left_down, int left_pressed, int left_released);
int nap_apps_handle_key(int key);

#endif
