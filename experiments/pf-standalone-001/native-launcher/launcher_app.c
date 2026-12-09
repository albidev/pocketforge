#include "launcher_app.h"
#include <string.h>

int pf_native_launcher_open(
    pf_native_launcher *state,
    const char *catalog_path)
{
    memset(state, 0, sizeof *state);

    if (!catalog_path)
        return 0;

    if (!pf_catalog_open(&state->catalog, catalog_path))
        return -1;

    if (state->catalog.count > PF_NATIVE_MATCH_CAP) {
        pf_catalog_close(&state->catalog);
        return -1;
    }

    state->catalog_ready = 1;
    return 0;
}

void pf_native_launcher_close(pf_native_launcher *state)
{
    if (state->catalog_ready)
        pf_catalog_close(&state->catalog);

    memset(state, 0, sizeof *state);
}

static void app_init(void *context)
{
    pf_native_launcher *state = context;

    memset(&state->launcher, 0, sizeof state->launcher);

    if (state->catalog_ready) {
        state->launcher.catalog = &state->catalog;
        state->launcher.matches = state->matches;
        state->launcher.match_capacity = PF_NATIVE_MATCH_CAP;
    }
}

static void app_handle(void *context, pf_action action)
{
    pf_native_launcher *state = context;
    pf_launcher_input(&state->launcher, action);
}

static void app_draw(void *context, pf_surface *surface)
{
    pf_native_launcher *state = context;
    pf_launcher_draw(surface, &state->launcher);
}

static int app_exit_requested(void *context)
{
    (void)context;
    return 0;
}

const pf_app pf_native_launcher_app = {
    .init = app_init,
    .handle = app_handle,
    .draw = app_draw,
    .exit_requested = app_exit_requested
};
