#include "app.h"
#include "check.h"

static int starts, stops, events, draws;
static void start(void) { ++starts; }
static void stop(void) { ++stops; }
static void event(const struct nextos_app_event *e) { if (e && e->type == NEXTOS_APP_EVENT_KEY) ++events; }
static void draw(void) { ++draws; }
static const struct nextos_app valid = { NEXTOS_APP_ABI_VERSION, "test.app", "Test App", start, stop, event, draw };
static const struct nextos_app bad_abi = { 99, "bad.app", "Bad App", start, stop, event, draw };

int main(void) {
    CHECK(nextos_app_count() == 0);
    CHECK(!nextos_app_register(0));
    CHECK(!nextos_app_register(&bad_abi));
    CHECK(nextos_app_register(&valid));
    CHECK(!nextos_app_register(&valid));
    CHECK(nextos_app_count() == 1);
    CHECK(nextos_app_find("test.app") == &valid);
    CHECK(nextos_app_find("missing") == 0);
    CHECK(nextos_app_at(0) == &valid);
    CHECK(nextos_app_at(1) == 0);
    CHECK(nextos_app_launch("test.app"));
    CHECK(starts == 1 && nextos_app_active() == &valid);
    struct nextos_app_event e = { NEXTOS_APP_EVENT_KEY, 0, 0, 'A', 0 };
    nextos_app_dispatch(&e);
    nextos_app_draw();
    CHECK(events == 1 && draws == 1);
    nextos_app_stop();
    CHECK(stops == 1 && nextos_app_active() == 0);
    CHECK(!nextos_app_launch("missing"));
    return check_report("app_test");
}
