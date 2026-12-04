/* SPDX-License-Identifier: MIT */
#include "app.h"

static const struct nextos_app *registry[NEXTOS_APP_MAX];
static unsigned registry_count;
static const struct nextos_app *active_app;

static int same(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static unsigned bounded_len(const char *s, unsigned limit) {
    unsigned n = 0;
    if (!s) return limit;
    while (s[n] && n <= limit) ++n;
    return n;
}

int nextos_app_register(const struct nextos_app *app) {
    if (!app || app->abi_version != NEXTOS_APP_ABI_VERSION || !app->id || !app->name ||
        !app->draw || !app->event || bounded_len(app->id, NEXTOS_APP_ID_MAX) > NEXTOS_APP_ID_MAX ||
        bounded_len(app->name, NEXTOS_APP_NAME_MAX) > NEXTOS_APP_NAME_MAX ||
        !app->id[0] || !app->name[0]) return 0;
    if (nextos_app_find(app->id) || registry_count >= NEXTOS_APP_MAX) return 0;
    registry[registry_count++] = app;
    return 1;
}

const struct nextos_app *nextos_app_find(const char *id) {
    if (!id) return 0;
    for (unsigned i = 0; i < registry_count; ++i)
        if (same(registry[i]->id, id)) return registry[i];
    return 0;
}

unsigned nextos_app_count(void) { return registry_count; }

const struct nextos_app *nextos_app_at(unsigned index) {
    return index < registry_count ? registry[index] : 0;
}

int nextos_app_launch(const char *id) {
    const struct nextos_app *app = nextos_app_find(id);
    if (!app) return 0;
    if (active_app && active_app->stop) active_app->stop();
    active_app = app;
    if (active_app->start) active_app->start();
    return 1;
}

void nextos_app_stop(void) {
    if (active_app && active_app->stop) active_app->stop();
    active_app = 0;
}

const struct nextos_app *nextos_app_active(void) { return active_app; }

void nextos_app_dispatch(const struct nextos_app_event *event) {
    if (active_app && active_app->event && event) active_app->event(event);
}

void nextos_app_draw(void) {
    if (active_app && active_app->draw) active_app->draw();
}
