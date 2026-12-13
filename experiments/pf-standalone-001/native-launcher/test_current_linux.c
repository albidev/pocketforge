/* No real device access: pipe events + memory framebuffer + fake owner. */
#include "current_linux.h"
#include <linux/input.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

#define W PF_NATIVE_WIDTH
#define H PF_NATIVE_HEIGHT
static pf_native_launcher launcher;
static uint32_t pixels[W * H];
static uint8_t framebuffer[W * H * 2];

typedef struct {
    int deny_input;
    int fail_release;
    unsigned acquired;
    unsigned released;
    unsigned order[4];
    unsigned count;
} owner;

static int take(void *ctx, pf_runtime_resource r)
{
    owner *o = ctx;
    assert(o->count < 4);
    o->order[o->count++] = (unsigned)r;
    if (o->deny_input && r == PF_RUNTIME_RES_INPUT)
        return 0;
    ++o->acquired;
    return 1;
}

static int give(void *ctx, pf_runtime_resource r)
{
    owner *o = ctx;
    assert(o->count < 4);
    o->order[o->count++] = 2u + (unsigned)r;
    ++o->released;
    return !(o->fail_release && r == PF_RUNTIME_RES_INPUT);
}

static const pf_resource_ops owner_ops = { .acquire = take, .release = give };
static uint64_t clock_ms(void *ctx) { return *(uint64_t *)ctx; }

static void emit(int fd, unsigned type, unsigned code, int value)
{
    struct input_event e = {0};
    e.type = type; e.code = code; e.value = value;
    assert(write(fd, &e, sizeof e) == (ssize_t)sizeof e);
}

enum scenario { OK, NO_OWNER, DENIED, BAD_DISPLAY, BAD_INPUT, RELEASE_FAIL, CANCEL };

static void run(enum scenario scenario)
{
    int fds[2];
    assert(pipe(fds) == 0);
    memset(framebuffer, 0, sizeof framebuffer);
    pf_linux_evdev input = PF_LINUX_EVDEV_INIT;
    input.fd = fds[0];
    input.count = 1;
    input.bindings[0] = (pf_ev_binding){BTN_SOUTH, 1u << 13};

    /* A synthetic descriptor value: fbdev_present only checks it then
     * uses the provided memory target. Never open or close a display. */
    pf_fbdev display = {
        .fd = 0, .target = {
            .memory = framebuffer, .size = sizeof framebuffer,
            .stride = W * 2, .width = W, .height = H, .format = PF_FB_RGB565
        }
    };
    if (scenario == BAD_DISPLAY)
        display.target.size = 1;
    if (scenario == BAD_INPUT) {
        char byte = 0;
        assert(write(fds[1], &byte, 1) == 1);
    } else {
        emit(fds[1], EV_SYN, SYN_REPORT, 0);
        emit(fds[1], EV_KEY, BTN_SOUTH, 1);
        emit(fds[1], EV_SYN, SYN_REPORT, 0);
    }
    assert(close(fds[1]) == 0);

    owner o = { .deny_input = scenario == DENIED,
                .fail_release = scenario == RELEASE_FAIL };
    pf_current_linux linux_ctx = {
        .owner = scenario == NO_OWNER ? NULL : &owner_ops,
        .owner_context = &o, .display = &display, .input = &input
    };
    pf_surface surface = {pixels, W, H, W};
    pf_native_runtime native = {
        .guard = { .ops = &pf_current_linux_ops.resources, .context = &linux_ctx },
        .ops = &pf_current_linux_ops, .context = &linux_ctx,
        .launcher = &launcher, .surface = &surface
    };
    pf_runtime rt;
    uint64_t now = 0;
    pf_runtime_init(&rt, &pf_native_runtime_adapter, &native, clock_ms, &now, 2000);
    assert(pf_runtime_launch(&rt, PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY) |
                                 PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT)) == PF_RUNTIME_OK);
    pf_runtime_status status = PF_RUNTIME_OK;
    for (unsigned step = 0; step < 16 && rt.state != PF_RUNTIME_IDLE; ++step) {
        now += 16;
        status = pf_runtime_step(&rt);
        if (scenario == CANCEL && rt.state == PF_RUNTIME_RUNNING) {
            status = pf_runtime_cancel(&rt);
            break;
        }
    }

    assert(rt.state == PF_RUNTIME_IDLE && !rt.held_resources &&
           !rt.foreground_owner && !native.opened && !linux_ctx.held);
    assert(o.acquired == o.released);
    if (scenario == NO_OWNER || scenario == DENIED) {
        assert(status == PF_RUNTIME_ERR_RESOURCE && native.frames == 0);
        assert(o.count == (scenario == NO_OWNER ? 0u : 3u));
        for (size_t i = 0; i < sizeof framebuffer; ++i)
            assert(framebuffer[i] == 0);
        if (scenario == DENIED)
            assert(o.order[0] == 0 && o.order[1] == 1 && o.order[2] == 2);
    } else {
        assert(o.count == 4 && o.order[0] == 0 && o.order[1] == 1 &&
               o.order[2] == 3 && o.order[3] == 2);
    }

    if (scenario == OK)
        assert(status == PF_RUNTIME_OK && rt.last_result == PF_RUNTIME_RESULT_EXITED &&
               native.frames == 2);
    if (scenario == BAD_DISPLAY)
        assert(status == PF_RUNTIME_ERR_ADAPTER && native.frames == 0);
    if (scenario == BAD_INPUT)
        assert(status == PF_RUNTIME_ERR_ADAPTER && native.frames == 1);
    if (scenario == CANCEL)
        assert(status == PF_RUNTIME_ERR_CANCELLED && native.frames == 1);
    if (scenario == RELEASE_FAIL) {
        assert(status == PF_RUNTIME_ERR_RESOURCE && linux_ctx.uncertain &&
               !pf_resource_ready(&native.guard));
        assert(!pf_current_linux_ops.resources.acquire(&linux_ctx, PF_RUNTIME_RES_DISPLAY));
    } else {
        assert(!linux_ctx.uncertain && pf_resource_ready(&native.guard));
    }

    assert(pf_linux_evdev_close(&input) == 0);
}

int main(void)
{
    for (int i = OK; i <= CANCEL; ++i)
        run((enum scenario)i);
    puts("[PASS] Current SDK Linux composition: seven synthetic lifecycle cases");
    puts("[GATED] Physical owner and independent startup not supplied");
    return 0;
}
