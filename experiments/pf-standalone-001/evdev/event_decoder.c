#include "event_decoder.h"

pf_ev_result pf_ev_feed(
    pf_ev_decoder *d,
    const pf_ev_binding *bindings,
    unsigned count,
    uint16_t type,
    uint16_t code,
    int32_t value)
{
    if (!d || (!bindings && count))
        return PF_EV_ERROR;

    if (type == PF_EV_SYN &&
        code == PF_SYN_DROPPED) {
        d->dropped = 1;
        return PF_EV_IDLE;
    }

    if (d->dropped) {
        if (type == PF_EV_SYN &&
            code == PF_SYN_REPORT)
            return PF_EV_RESYNC;

        return PF_EV_IDLE;
    }

    if (type == PF_EV_SYN &&
        code == PF_SYN_REPORT) {
        d->committed = d->pending;
        return PF_EV_FRAME;
    }

    if (type != PF_EV_KEY)
        return PF_EV_IDLE;

    if (value != 0 && value != 1)
        return PF_EV_IDLE;

    for (unsigned i = 0; i < count; ++i) {
        if (bindings[i].code != code)
            continue;

        if (value == 1)
            d->pending |= bindings[i].mask;
        else
            d->pending &= ~bindings[i].mask;
    }

    return PF_EV_IDLE;
}

void pf_ev_resync(
    pf_ev_decoder *d,
    uint32_t state)
{
    if (!d)
        return;

    d->pending = state;
    d->committed = state;
    d->dropped = 0;
}
