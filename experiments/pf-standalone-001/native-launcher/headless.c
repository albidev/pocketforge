#include "launcher_app.h"

#ifdef PF_NATIVE_FBDEV
#include "backend_fbdev.h"
static pf_fbdev framebuffer;
#endif

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define SCRIPT_MAX 32u

static pf_native_launcher state;

static uint32_t pixels[
    PF_NATIVE_WIDTH * PF_NATIVE_HEIGHT
];

typedef struct {
    pf_action actions[SCRIPT_MAX];
    size_t count;
    size_t cursor;
    unsigned frame;
} backend_state;

static pf_app_input next_action(
    void *context, pf_action *action)
{
    backend_state *backend = context;

    if (backend->cursor == backend->count)
        return PF_APP_INPUT_END;

    *action = backend->actions[backend->cursor++];
    return PF_APP_INPUT_ACTION;
}

static int present(
    void *context, const pf_surface *surface)
{
    backend_state *backend = context;

#ifdef PF_NATIVE_FBDEV
    if (pf_fbdev_present(&framebuffer, surface))
        return -1;
#endif

    return printf(
        "%03u %s %08" PRIx32 "\n",
        backend->frame++,
        pf_launcher_screen_name(
            pf_launcher_screen(&state.launcher)),
        pf_surface_hash(surface)) < 0;
}

static int parse(
    backend_state *backend, const char *script)
{
    static const char tokens[] = "UDLRABY<>";

    while (*script) {
        if (backend->count == SCRIPT_MAX)
            return -1;

        const char *token = strchr(tokens, *script++);

        if (!token)
            return -1;

        backend->actions[backend->count++] =
            (pf_action)(token - tokens);
    }

    return 0;
}

int main(int argc, char **argv)
{
    backend_state backend = {0};

    if (argc < 2 || argc > 3 ||
        parse(&backend, argv[1])) {
        fputs(
            "Usage: native-launcher SCRIPT [CATALOG]\n",
            stderr);
        return 2;
    }

    if (pf_native_launcher_open(
            &state, argc == 3 ? argv[2] : NULL)) {
        fputs("Catalog open failed.\n", stderr);
        return 3;
    }

    pf_surface surface = {
        pixels,
        PF_NATIVE_WIDTH,
        PF_NATIVE_HEIGHT,
        PF_NATIVE_WIDTH
    };

    pf_app_runner runner = {
        .app = &pf_native_launcher_app,
        .state = &state,
        .surface = &surface,
        .phase = PF_APP_NEW
    };

    const pf_app_backend callbacks = {
        .next_action = next_action,
        .present = present
    };

    #ifdef PF_NATIVE_FBDEV
    if (pf_fbdev_open(&framebuffer, "/dev/fb0")) {
        perror("Framebuffer open failed");
        pf_native_launcher_close(&state);
        return 5;
    }
#endif

    pf_app_run_result result =
        pf_app_run(&runner, &callbacks, &backend);

#ifdef PF_NATIVE_FBDEV
    pf_fbdev_close(&framebuffer);
#endif

    pf_native_launcher_close(&state);

    if (fflush(stdout) == EOF)
        return 4;

    return result == PF_APP_RUN_INPUT_END ||
           result == PF_APP_RUN_EXITED ? 0 : 4;
}
