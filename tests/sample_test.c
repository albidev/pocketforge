#include "pf_app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

typedef struct {
    pf_app_runner *runner;
    char trace[8];
    size_t length;
    pf_action action;
    int exit_value;
} probe;

static const pf_action accept = PF_ACCEPT;
static const pf_action unknown = (pf_action)91;

static void record(probe *p, char event)
{
    pf_app_runner *r = p->runner;
    const pf_action *events[] = {NULL, &accept, &unknown};
    for (size_t i = 0; i < 3; ++i) {
        CHECK(pf_app_frame(r, events[i]) == PF_APP_BUSY);
        CHECK(r->phase == PF_APP_DISPATCHING);
        CHECK(r->state == p);
    }
    CHECK(p->length + 1 < sizeof p->trace);
    p->trace[p->length++] = event;
    p->trace[p->length] = '\0';
}

static void init(void *state)
{
    record(state, 'I');
}

static void handle(void *state, pf_action action)
{
    probe *p = state;
    p->action = action;
    record(p, 'A');
}

static int exiting(void *state)
{
    probe *p = state;
    record(p, 'E');
    return p->exit_value;
}

static void draw(void *state, pf_surface *surface)
{
    probe *p = state;
    CHECK(surface == p->runner->surface);
    ++surface->pixels[0];
    record(p, 'D');
}

static void expect_trace(probe *p, const char *expected)
{
    CHECK(strcmp(p->trace, expected) == 0);
    p->length = 0;
    p->trace[0] = '\0';
}

static void test_lifecycle(int exit_value, int exit_on_init)
{
    static const pf_app callbacks = {init, handle, draw, exiting};
    uint32_t pixel = 0;
    pf_surface surface = {&pixel, 1, 1, 1};
    probe p = {0};
    pf_app_runner runner = {&callbacks, &p, &surface, PF_APP_NEW};
    p.runner = &runner;
    CHECK(pf_app_frame(&runner, &accept) == PF_APP_INVALID);
    CHECK(pf_app_frame(&runner, &unknown) == PF_APP_INVALID);
    expect_trace(&p, "");
    if (exit_on_init) {
        p.exit_value = exit_value;
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_EXITED);
        expect_trace(&p, "IE");
        CHECK(pixel == 0);
    } else {
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_DRAWN);
        expect_trace(&p, "IED");
        CHECK(pixel == 1);
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_INVALID);
        CHECK(pf_app_frame(&runner, &unknown) == PF_APP_INVALID);
        expect_trace(&p, "");
        for (unsigned i = 0; i < PF_ACTION_COUNT; ++i) {
            pf_action action = (pf_action)i;
            CHECK(pf_app_frame(&runner, &action) == PF_APP_DRAWN);
            expect_trace(&p, "AED");
            CHECK(p.action == action);
        }
        p.exit_value = exit_value;
        CHECK(pf_app_frame(&runner, &accept) == PF_APP_EXITED);
        expect_trace(&p, "AE");
        CHECK(pixel == 1 + PF_ACTION_COUNT);
    }
    CHECK(pf_app_frame(&runner, NULL) == PF_APP_EXITED);
    CHECK(pf_app_frame(&runner, &accept) == PF_APP_EXITED);
    CHECK(pf_app_frame(&runner, &unknown) == PF_APP_EXITED);
    expect_trace(&p, "");
    CHECK(runner.phase == PF_APP_STOPPED);
    CHECK(runner.app == &callbacks);
    CHECK(runner.surface == &surface);
    CHECK(runner.state == &p);
}

int main(void)
{
    const int exits[] = {1, -1, 2};
    for (size_t i = 0; i < sizeof exits / sizeof exits[0]; ++i) {
        test_lifecycle(exits[i], 0);
        test_lifecycle(exits[i], 1);
    }
    puts("sample lifecycle: 12/12 phase/events, 9 actions, 6 exit scenarios");
    return 0;
}
