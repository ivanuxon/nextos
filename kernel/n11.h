/* SPDX-License-Identifier: MIT */
#ifndef NXOS_N11_H
#define NXOS_N11_H
#include <stdint.h>

#define N11_PROTOCOL_MAJOR 1u
#define N11_PROTOCOL_MINOR 0u
#define N11_MAX_CLIENTS 16u
#define N11_MAX_SURFACES 32u
#define N11_NAME_MAX 31u

typedef uint32_t n11_client_id;
typedef uint32_t n11_surface_id;

enum n11_event_type {
    N11_EVENT_NONE = 0,
    N11_EVENT_POINTER_MOVE,
    N11_EVENT_POINTER_DOWN,
    N11_EVENT_POINTER_UP,
    N11_EVENT_KEY_DOWN,
    N11_EVENT_KEY_UP,
    N11_EVENT_FOCUS_IN,
    N11_EVENT_FOCUS_OUT,
    N11_EVENT_CLOSE_REQUEST,
    N11_EVENT_CONFIGURE
};

struct n11_event {
    enum n11_event_type type;
    int32_t x, y;
    int32_t width, height;
    uint32_t key;
    uint32_t buttons;
    uint32_t serial;
};

struct n11_surface {
    n11_surface_id id;
    n11_client_id owner;
    uint32_t *pixels;       /* client-owned ARGB/XRGB pixel buffer */
    uint32_t width, height;
    uint32_t stride;        /* pixels per row, not bytes */
    uint32_t generation;
    uint8_t visible;
    uint8_t alive;
};

struct n11_client {
    n11_client_id id;
    char name[N11_NAME_MAX + 1u];
    uint8_t alive;
};

void n11_init(void);
n11_client_id n11_client_connect(const char *name);
int n11_client_disconnect(n11_client_id client);
int n11_client_valid(n11_client_id client);
const struct n11_client *n11_client_get(n11_client_id client);
n11_surface_id n11_surface_create(n11_client_id client, uint32_t *pixels,
                                  uint32_t width, uint32_t height, uint32_t stride);
int n11_surface_destroy(n11_client_id client, n11_surface_id surface);
struct n11_surface *n11_surface_get(n11_surface_id surface);
int n11_surface_damage(n11_client_id client, n11_surface_id surface,
                       int x, int y, int width, int height);
int n11_event_send(n11_client_id client, const struct n11_event *event);
int n11_event_poll(n11_client_id client, struct n11_event *event);
#endif
