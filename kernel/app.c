/* SPDX-License-Identifier: MIT */
#include "app.h"

static const struct nextos_app *registry[NEXTOS_APP_MAX];
static unsigned registry_count;
static const struct nextos_app *running[NEXTOS_APP_MAX];
static unsigned running_count;
static int active_index = -1;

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

int nextos_app_is_running(const char *id) {
    if (!id) return 0;
    for (unsigned i=0;i<running_count;i++) if (same(running[i]->id,id)) return 1;
    return 0;
}

unsigned nextos_app_running_count(void) { return running_count; }
const struct nextos_app *nextos_app_running_at(unsigned index) {
    return index<running_count ? running[index] : 0;
}
int nextos_app_select(const char *id) {
    if (!id) return 0;
    for (unsigned i=0;i<running_count;i++) if (same(running[i]->id,id)) {
        active_index=(int)i; return 1;
    }
    return 0;
}
int nextos_app_launch(const char *id) {
    const struct nextos_app *app=nextos_app_find(id);
    if (!app) return 0;
    for (unsigned i=0;i<running_count;i++) {
        if (running[i]==app) { active_index=(int)i; return 1; }
    }
    if (running_count>=NEXTOS_APP_RUNNING_MAX) return 0;
    running[running_count]=app;
    active_index=(int)running_count++;
    if (app->start) app->start();
    return 1;
}
void nextos_app_stop(void) {
    if (active_index<0 || (unsigned)active_index>=running_count) return;
    const struct nextos_app *app=running[active_index];
    if (app->stop) app->stop();
    for (unsigned i=(unsigned)active_index+1;i<running_count;i++) running[i-1]=running[i];
    --running_count;
    active_index=running_count ? (int)running_count-1 : -1;
}
const struct nextos_app *nextos_app_active(void) {
    return active_index>=0 && (unsigned)active_index<running_count ? running[active_index] : 0;
}

void nextos_app_dispatch(const struct nextos_app_event *event) {
    const struct nextos_app *app=nextos_app_active();
    if (app && app->event && event) app->event(event);
}

void nextos_app_draw(void) {
    const struct nextos_app *app=nextos_app_active();
    if (app && app->draw) app->draw();
}
