#include "native_runtime.h"
#include "runtime_input.h"
#include <linux/input.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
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
    pf_linux_evdev input;
    int writer;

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


static const pf_ev_binding bindings[] = {
    {BTN_DPAD_UP,    1u << 4},
    {BTN_DPAD_DOWN,  1u << 6},
    {BTN_DPAD_LEFT,  1u << 7},
    {BTN_DPAD_RIGHT, 1u << 5},
    {BTN_SOUTH,      1u << 13},
    {BTN_EAST,       1u << 14},
    {BTN_NORTH,      1u << 15},
    {BTN_TL,         1u << 10},
    {BTN_TR,         1u << 11}
};

static int emit(int fd, unsigned type,
                unsigned code, int value)
{
    struct input_event event = {0};

    event.type = type;
    event.code = code;
    event.value = value;

    return write(fd, &event, sizeof event)
        == (ssize_t)sizeof event;
}

static int setup_input(simulation *s)
{
    int fds[2];

    if (pipe(fds))
        return -1;

    if (fcntl(fds[0], F_SETFL, O_NONBLOCK)) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }

    s->input.fd = fds[0];
    s->writer = fds[1];

    s->input.count =
        sizeof bindings / sizeof bindings[0];

    memcpy(s->input.bindings,
           bindings, sizeof bindings);

    return 0;
}

static pf_native_event poll(void *ctx, pf_action *action)
{
    simulation *s = ctx;
    static const char keys[] = "UDLRABY<>";

    if (!(s->held &
          PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT)))
        return PF_NATIVE_EVENT_ERROR;

    if (s->fault && !strcmp(s->fault, "input"))
        return PF_NATIVE_EVENT_ERROR;

    if (s->neutral) {
        if (s->cursor) {
            const char *p = strchr(
                keys, s->script[s->cursor - 1]);

            if (!p || !emit(s->writer, EV_KEY,
                            bindings[p - keys].code, 0))
                return PF_NATIVE_EVENT_ERROR;
        }

        s->neutral = 0;
    } else {
        char key = s->script[s->cursor];

        if (!key) {
            if (close(s->writer))
                return PF_NATIVE_EVENT_ERROR;

            s->writer = -1;

            return pf_ev_runtime_poll(
                &s->input, action);
        }

        const char *p = strchr(keys, key);

        if (!p || !emit(s->writer, EV_KEY,
                        bindings[p - keys].code, 1))
            return PF_NATIVE_EVENT_ERROR;

        ++s->cursor;
        s->neutral = 1;
    }

    if (!emit(s->writer, EV_SYN, SYN_REPORT, 0))
        return PF_NATIVE_EVENT_ERROR;

    return pf_ev_runtime_poll(&s->input, action);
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
        .input = PF_LINUX_EVDEV_INIT,
        .writer = -1,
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

    if (setup_input(&sim))
        return 7;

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
        != PF_RUNTIME_OK) {
        pf_linux_evdev_close(&sim.input);
        close(sim.writer);
        return 3;
    }

    pf_runtime_status status = PF_RUNTIME_OK;

    while (rt.state != PF_RUNTIME_IDLE) {
        sim.now += 16;
        status = pf_runtime_step(&rt);

        if (status != PF_RUNTIME_OK)
            break;
    }

    if (rt.state != PF_RUNTIME_IDLE)
        pf_runtime_cancel(&rt);

    if (pf_linux_evdev_close(&sim.input))
        return 7;

    if (sim.writer >= 0 && close(sim.writer))
        return 7;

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

        fprintf(stderr, "[PASS] Injected fault: %s\n",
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
