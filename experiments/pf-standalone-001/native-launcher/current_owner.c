#include "current_owner.h"

static int valid(const pf_current_owner *o, pf_runtime_resource r)
{
    return o && o->ops && o->ops->claim && o->ops->attach &&
           o->ops->detach && o->ops->restore &&
           (r == PF_RUNTIME_RES_DISPLAY || r == PF_RUNTIME_RES_INPUT);
}

static int acquire(void *ctx, pf_runtime_resource r)
{
    pf_current_owner *o = ctx;
    if (!valid(o, r) || o->uncertain)
        return 0;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    if (o->held & bit)
        return 0;

    pf_handoff_result result = o->ops->claim(o->context, r);
    if (result != PF_HANDOFF_OK) {
        if (result != PF_HANDOFF_DENIED)
            o->uncertain |= bit;
        return 0;
    }

    result = o->ops->attach(o->context, r);
    if (result == PF_HANDOFF_OK) {
        o->held |= bit;
        return 1;
    }

    /* Only a confirmed clean attach failure permits restoring ownership.
     * An unknown attach may have retained a device handle or mapping. */
    if (result != PF_HANDOFF_DENIED ||
        o->ops->restore(o->context, r) != PF_HANDOFF_OK)
        o->uncertain |= bit;
    return 0;
}

static int release(void *ctx, pf_runtime_resource r)
{
    pf_current_owner *o = ctx;
    if (!valid(o, r))
        return 0;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    if (!(o->held & bit))
        return 0;
    o->held &= ~bit;

    /* Restoration must never race a possibly attached backend. */
    if (o->ops->detach(o->context, r) != PF_HANDOFF_OK ||
        o->ops->restore(o->context, r) != PF_HANDOFF_OK) {
        o->uncertain |= bit;
        return 0;
    }
    return 1;
}

const pf_resource_ops pf_current_owner_ops = {
    .acquire = acquire,
    .release = release
};
