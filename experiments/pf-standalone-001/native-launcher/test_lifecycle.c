#include "launcher_app.h"
#include "backend_input.h"
#include "fb_blit.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#define W PF_NATIVE_WIDTH
#define H PF_NATIVE_HEIGHT

static pf_native_launcher state;
static uint32_t pixels[W * H];
static uint8_t framebuffer[W * H * 2];

typedef struct {
    pf_native_input input;
    volatile uint32_t words[2];
    const uint32_t *events;
    size_t count;
    size_t cursor;
    unsigned frames;
    unsigned fail_frame;
    int fail_input;
    pf_fb_target target;
} simulation;

static pf_app_input next_action(
    void *context, pf_action *action)
{
    simulation *s = context;

    if (s->fail_input)
        return PF_APP_INPUT_ERROR;

    while (s->cursor < s->count) {
        s->words[0] = s->events[s->cursor++];

        pf_native_input_result result =
            pf_native_input_poll(&s->input, action);

        if (result == PF_NATIVE_INPUT_ACTION)
            return PF_APP_INPUT_ACTION;

        if (result == PF_NATIVE_INPUT_ERROR)
            return PF_APP_INPUT_ERROR;
    }

    return PF_APP_INPUT_END;
}

static int present(
    void *context, const pf_surface *surface)
{
    simulation *s = context;

    if (s->fail_frame &&
        s->frames + 1 == s->fail_frame)
        return -1;

    if (pf_fb_blit(&s->target, surface))
        return -1;

    printf("%03u %s %08" PRIx32 "\n",
           s->frames,
           pf_launcher_screen_name(
               pf_launcher_screen(&state.launcher)),
           pf_surface_hash(surface));

    ++s->frames;
    return 0;
}

static void run_case(
    unsigned fail_frame,
    int fail_input,
    pf_app_run_result expected,
    unsigned expected_frames)
{
    /* Physical sequence: R A B L A B. */
    static const uint32_t events[] = {
        0, 1u << 5,
        0, 1u << 13,
        0, 1u << 14,
        0, 1u << 7,
        0, 1u << 13,
        0, 1u << 14,
        0
    };

    simulation sim = {
        .events = events,
        .count = sizeof events / sizeof events[0],
        .fail_frame = fail_frame,
        .fail_input = fail_input,
        .target = {
            .memory = framebuffer,
            .size = sizeof framebuffer,
            .stride = W * 2,
            .width = W,
            .height = H,
            .format = PF_FB_RGB565
        }
    };

    sim.input.ipc.words = sim.words;

    memset(framebuffer, 0, sizeof framebuffer);

    assert(pf_native_launcher_open(&state, NULL) == 0);

    pf_surface surface = {pixels, W, H, W};

    pf_app_runner runner = {
        .app = &pf_native_launcher_app,
        .state = &state,
        .surface = &surface,
        .phase = PF_APP_NEW
    };

    const pf_app_backend backend = {
        .next_action = next_action,
        .present = present
    };

    assert(pf_app_run(&runner, &backend, &sim)
           == expected);

    assert(runner.phase == PF_APP_STOPPED);
    assert(sim.frames == expected_frames);

    sim.input.ipc.words = NULL;

    pf_native_launcher_close(&state);
}

int main(void)
{
    puts("=== NORMAL LIFECYCLE ===");

    run_case(0, 0, PF_APP_RUN_INPUT_END, 7);

    puts("[PASS] Complete native input/render lifecycle");

    puts("=== PRESENT FAILURE ===");

    run_case(3, 0, PF_APP_RUN_PRESENT_ERROR, 2);

    puts("[PASS] Presentation failure propagated");

    puts("=== INPUT FAILURE ===");

    run_case(0, 1, PF_APP_RUN_INPUT_ERROR, 1);

    puts("[PASS] Input failure propagated");
    puts("[PASS] All runners stopped");

    return 0;
}
