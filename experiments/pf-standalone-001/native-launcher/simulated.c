#include "native_runtime.h"
#include "backend_input.h"
#include "fb_blit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#define W PF_NATIVE_WIDTH
#define H PF_NATIVE_HEIGHT

static pf_native_launcher launcher;
static uint32_t pixels[W * H];
static uint8_t framebuffer[W * H * 2];

typedef struct {
    pf_native_input input;
    volatile uint32_t words[2];

    const char *script;
    const char *fault;
    size_t cursor;
    int neutral;

    unsigned held;
    unsigned frames;

    uint64_t now;
    pf_fb_target target;
} simulation;

static int acquire(void *ctx, pf_runtime_resource r)
{
    simulation *s = ctx;
    unsigned bit = PF_RUNTIME_RES_BIT(r);

    if (r != PF_RUNTIME_RES_DISPLAY &&
        r != PF_RUNTIME_RES_INPUT)
        return 0;

    if (s->held & bit)
        return 0;

    if (s->fault && !strcmp(s->fault, "acquire") &&
        r == PF_RUNTIME_RES_INPUT)
        return 0;

    s->held |= bit;
    return 1;
}

static int release(void *ctx, pf_runtime_resource r)
{
    simulation *s = ctx;
    unsigned bit = PF_RUNTIME_RES_BIT(r);

    if (!(s->held & bit))
        return 0;

    if (s->fault && !strcmp(s->fault, "release") &&
        r == PF_RUNTIME_RES_DISPLAY)
        return 0;

    s->held &= ~bit;
    return 1;
}

static pf_native_event poll(void *ctx, pf_action *action)
{
    simulation *s = ctx;

    static const char keys[] = "UDLRABY<>";
    static const unsigned bits[] = {
        4, 6, 7, 5, 13, 14, 15, 10, 11
    };

    if (!(s->held &
          PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT)))
        return PF_NATIVE_EVENT_ERROR;

    if (s->fault && !strcmp(s->fault, "input"))
        return PF_NATIVE_EVENT_ERROR;

    if (s->neutral) {
        s->words[0] = 0;
        s->neutral = 0;
    } else {
        char key = s->script[s->cursor];

        if (!key)
            return PF_NATIVE_EVENT_END;

        const char *p = strchr(keys, key);

        if (!p)
            return PF_NATIVE_EVENT_ERROR;

        s->words[0] = 1u << bits[p - keys];
        ++s->cursor;
        s->neutral = 1;
    }

    switch (pf_native_input_poll(&s->input, action)) {
    case PF_NATIVE_INPUT_IDLE:
        return PF_NATIVE_EVENT_IDLE;

    case PF_NATIVE_INPUT_ACTION:
        return PF_NATIVE_EVENT_ACTION;

    default:
        return PF_NATIVE_EVENT_ERROR;
    }
}

static int present(void *ctx, const pf_surface *surface)
{
    simulation *s = ctx;

    if (!(s->held &
          PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY)))
        return -1;

    if (s->fault && !strcmp(s->fault, "present") &&
        s->frames == 1)
        return -1;

    if (pf_fb_blit(&s->target, surface))
        return -1;

    if (printf("%03u %s %08" PRIx32 "\n",
        s->frames,
        pf_launcher_screen_name(
            pf_launcher_screen(&launcher.launcher)),
        pf_surface_hash(surface)) < 0)
        return -1;

    ++s->frames;
    return 0;
}

static uint64_t clock_ms(void *ctx)
{
    return ((simulation *)ctx)->now;
}

static const pf_native_runtime_ops ops = {
    .resources = {
        .acquire = acquire,
        .release = release
    },
    .poll = poll,
    .present = present
};

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 ||
        strlen(argv[1]) > 32 ||
        strspn(argv[1], "UDLRABY<>") != strlen(argv[1])) {
        fputs("Usage: native-sim SCRIPT [CATALOG]\n",
              stderr);
        return 2;
    }

    simulation sim = {
        .script = argv[1],
        .fault = getenv("PF_SIM_FAULT"),
        .neutral = 1,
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

    pf_surface surface = {pixels, W, H, W};

    pf_native_runtime native = {
        .guard = {
            .ops = &ops.resources,
            .context = &sim
        },
        .ops = &ops,
        .context = &sim,
        .launcher = &launcher,
        .surface = &surface,
        .catalog_path = argc == 3 ? argv[2] : NULL
    };

    pf_runtime rt;

    pf_runtime_init(
        &rt,
        &pf_native_runtime_adapter,
        &native,
        clock_ms,
        &sim,
        2000
    );

    unsigned resources =
        PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY) |
        PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT);

    if (pf_runtime_launch(&rt, resources)
        != PF_RUNTIME_OK)
        return 3;

    pf_runtime_status status = PF_RUNTIME_OK;

    while (rt.state != PF_RUNTIME_IDLE) {
        sim.now += 16;
        status = pf_runtime_step(&rt);

        if (status != PF_RUNTIME_OK)
            break;
    }

    if (rt.state != PF_RUNTIME_IDLE)
        pf_runtime_cancel(&rt);

    sim.input.ipc.words = NULL;

    if (sim.fault) {
        int terminal =
            rt.state == PF_RUNTIME_IDLE &&
            rt.launcher_restored &&
            !rt.foreground_owner &&
            !rt.held_resources &&
            !native.opened &&
            native.runner.phase == PF_APP_STOPPED;

        int valid = 0;

        if (!strcmp(sim.fault, "acquire"))
            valid = status == PF_RUNTIME_ERR_RESOURCE &&
                rt.last_result == PF_RUNTIME_RESULT_FAILED &&
                !sim.held && !sim.frames &&
                pf_resource_ready(&native.guard);

        else if (!strcmp(sim.fault, "input") ||
                 !strcmp(sim.fault, "present"))
            valid = status == PF_RUNTIME_ERR_ADAPTER &&
                rt.last_result == PF_RUNTIME_RESULT_FAILED &&
                !sim.held && sim.frames == 1 &&
                pf_resource_ready(&native.guard);

        else if (!strcmp(sim.fault, "release"))
            valid = status == PF_RUNTIME_ERR_RESOURCE &&
                rt.last_result == PF_RUNTIME_RESULT_RELEASE_FAILED &&
                sim.held == PF_RUNTIME_RES_BIT(
                    PF_RUNTIME_RES_DISPLAY) &&
                native.guard.leases[PF_RUNTIME_RES_DISPLAY] ==
                    PF_LEASE_UNCERTAIN &&
                !pf_resource_ready(&native.guard);

        if (!terminal || !valid)
            return 6;

        fprintf(stderr, "[PASS] Injected fault: %s\\n",
                sim.fault);

        return fflush(stdout) ? 5 : 0;
    }

    if (status != PF_RUNTIME_OK ||
        rt.last_result != PF_RUNTIME_RESULT_EXITED ||
        !rt.launcher_restored ||
        rt.held_resources ||
        sim.held ||
        native.opened ||
        native.runner.phase != PF_APP_STOPPED ||
        !pf_resource_ready(&native.guard) ||
        native.frames != sim.frames ||
        sim.frames != strlen(sim.script) + 1) {
        fputs("[FAIL] Native runtime lifecycle\n", stderr);
        return 4;
    }

    if (fflush(stdout))
        return 5;

    return 0;
}
