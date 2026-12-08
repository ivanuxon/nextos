/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_APP_H
#define NEXTOS_APP_H

#include <stdint.h>
#include "gui.h"

#define NEXTOS_APP_ABI_VERSION 1u
#define NEXTOS_APP_MAX 16u
#define NEXTOS_APP_RUNNING_MAX 6u
#define NEXTOS_APP_ID_MAX 31u
#define NEXTOS_APP_NAME_MAX 47u

enum nextos_app_event_type {
    NEXTOS_APP_EVENT_NONE = 0,
    NEXTOS_APP_EVENT_MOUSE_MOVE,
    NEXTOS_APP_EVENT_MOUSE_DOWN,
    NEXTOS_APP_EVENT_MOUSE_UP,
    NEXTOS_APP_EVENT_KEY
};

struct nextos_app_event {
    enum nextos_app_event_type type;
    int x, y;
    int key;
    uint8_t buttons;
};

struct nextos_app {
    uint32_t abi_version;
    const char *id;
    const char *name;
    void (*start)(void);
    void (*stop)(void);
    void (*event)(const struct nextos_app_event *event);
    void (*draw)(void);
};

int nextos_app_register(const struct nextos_app *app);
const struct nextos_app *nextos_app_find(const char *id);
unsigned nextos_app_count(void);
const struct nextos_app *nextos_app_at(unsigned index);
int nextos_app_launch(const char *id);
void nextos_app_stop(void);
const struct nextos_app *nextos_app_active(void);
unsigned nextos_app_running_count(void);
const struct nextos_app *nextos_app_running_at(unsigned index);
int nextos_app_select(const char *id);
int nextos_app_is_running(const char *id);
void nextos_app_dispatch(const struct nextos_app_event *event);
void nextos_app_draw(void);

#endif
