#include "current_linux.h"
#include "runtime_input.h"

static int supported(pf_runtime_resource r)
{
    return r == PF_RUNTIME_RES_DISPLAY || r == PF_RUNTIME_RES_INPUT;
}

static int acquire(void *ctx, pf_runtime_resource r)
{
    pf_current_linux *c = ctx;
    if (!c || !supported(r) || c->uncertain ||
        !c->owner || !c->owner->acquire || !c->owner->release ||
        !c->display || !c->input)
        return 0;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    if (c->held & bit)
        return 0;
    if (!c->owner->acquire(c->owner_context, r))
        return 0;
    c->held |= bit;
    return 1;
}

static int release(void *ctx, pf_runtime_resource r)
{
    pf_current_linux *c = ctx;
    if (!c || !supported(r) || !c->owner || !c->owner->release)
        return 0;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    if (!(c->held & bit))
        return 0;
    /* Never retry an uncertain release. Other held resources still get
     * their single release attempt, even if an earlier release failed. */
    c->held &= ~bit;
    if (!c->owner->release(c->owner_context, r)) {
        c->uncertain = 1;
        return 0;
    }
    return 1;
}

static int active(const pf_current_linux *c)
{
    unsigned both = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY) |
                    PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT);
    return c && !c->uncertain && c->held == both &&
           c->display && c->input &&
           c->display->fd >= 0 && c->input->fd >= 0;
}

static pf_native_event poll_input(void *ctx, pf_action *action)
{
    pf_current_linux *c = ctx;
    if (!active(c))
        return PF_NATIVE_EVENT_ERROR;
    return pf_ev_runtime_poll(c->input, action);
}

static int present(void *ctx, const pf_surface *surface)
{
    pf_current_linux *c = ctx;
    if (!active(c))
        return -1;
    return pf_fbdev_present(c->display, surface);
}

const pf_native_runtime_ops pf_current_linux_ops = {
    .resources = { .acquire = acquire, .release = release },
    .poll = poll_input,
    .present = present
};
