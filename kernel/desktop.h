/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_DESKTOP_H
#define NEXTOS_DESKTOP_H
#include "gfx.h"
#include "input.h"
#include "shell.h"
#define DESKTOP_TASKBAR_H 36
#define DESKTOP_WIN_W 590
#define DESKTOP_WIN_H 430
enum menu_item { MENU_TERMINAL=0, MENU_MY_COMPUTER, MENU_NAP_PACKAGES, MENU_TASK_MANAGER, MENU_SHUTDOWN, MENU_ITEM_COUNT };
enum desktop_icon { ICON_MY_COMPUTER=0, ICON_NAP_PACKAGES, ICON_TASK_MANAGER, ICON_CALCULATOR, ICON_NOTES, ICON_COUNT };
struct desktop { int win_x,win_y,window_open,start_open,task_manager_open; int mouse_x,mouse_y,mouse_left,dragging,drag_dx,drag_dy; unsigned long ticks; };
void desktop_init(struct desktop *d);
enum shell_action desktop_mouse(struct desktop *d,struct shell *sh,const struct mouse_event *ev);
void desktop_draw(const struct desktop *d,const struct shell *sh);
struct rect desktop_start_button_rect(void); struct rect desktop_taskbar_button_rect(void); struct rect desktop_window_rect(const struct desktop *d); struct rect desktop_title_rect(const struct desktop *d); struct rect desktop_minimize_rect(const struct desktop *d); struct rect desktop_close_rect(const struct desktop *d); struct rect desktop_menu_rect(void); struct rect desktop_menu_item_rect(enum menu_item item); struct rect desktop_icon_rect(enum desktop_icon icon);
#endif
