#define _POSIX_C_SOURCE 200809L

#include "launcher_app.h"
#include "backend_fbdev.h"
#include "backend_input.h"

#include <stdio.h>
#include <signal.h>
#include <time.h>
#include <string.h>

static volatile sig_atomic_t stopped;

static pf_native_launcher state;

static uint32_t pixels[
    PF_NATIVE_WIDTH * PF_NATIVE_HEIGHT
];

typedef struct {
    pf_fbdev framebuffer;
    pf_native_input input;
} native_context;

static void stop_handler(int sig)
{
    (void)sig;
    stopped = 1;
}

static pf_app_input next_action(
    void *context, pf_action *action)
{
    native_context *native = context;

    const struct timespec delay = {
        .tv_sec = 0,
        .tv_nsec = 16000000
    };

    while (!stopped) {
        pf_native_input_result result =
            pf_native_input_poll(
                &native->input, action);

        if (result == PF_NATIVE_INPUT_ACTION)
            return PF_APP_INPUT_ACTION;

        if (result == PF_NATIVE_INPUT_ERROR)
            return PF_APP_INPUT_ERROR;

        nanosleep(&delay, NULL);
    }

    return PF_APP_INPUT_END;
}

static int present(
    void *context, const pf_surface *surface)
{
    native_context *native = context;

    return pf_fbdev_present(
        &native->framebuffer, surface);
}

int main(int argc, char **argv)
{
    native_context native = {0};

    if (argc != 2 || strcmp(argv[1], "--check")) {
        fputs("Usage: native-launcher --check\n",
              stderr);
        return 2;
    }

    struct sigaction sa = {0};
    sa.sa_handler = stop_handler;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) ||
        sigaction(SIGTERM, &sa, NULL)) {
        perror("Signal setup");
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

    /*
     * Integration checkpoint only.
     * Physical execution remains gated by
     * display ownership and device validation.
     */
    (void)native;
    (void)runner;
    (void)callbacks;

    puts("[PASS] Interactive runtime linked");
    puts("[GATED] Physical display execution");

    return 0;
}
