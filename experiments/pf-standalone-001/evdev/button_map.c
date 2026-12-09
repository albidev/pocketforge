#include "button_map.h"

int pf_ev_map_validate(
    const pf_ev_binding *bindings,
    unsigned count,
    uint32_t allowed_mask)
{
    uint32_t used = 0;

    if (!bindings || !count ||
        count > PF_EV_MAX_BINDINGS ||
        !allowed_mask)
        return 0;

    for (unsigned i = 0; i < count; ++i) {
        uint32_t mask = bindings[i].mask;

        if (!bindings[i].code ||
            bindings[i].code > PF_EV_KEY_MAX)
            return 0;

        if (!mask || (mask & (mask - 1u)))
            return 0;

        if (mask & ~allowed_mask)
            return 0;

        if (used & mask)
            return 0;

        for (unsigned j = 0; j < i; ++j) {
            if (bindings[j].code ==
                bindings[i].code)
                return 0;
        }

        used |= mask;
    }

    return 1;
}
