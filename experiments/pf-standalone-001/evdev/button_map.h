#ifndef PF_EV_BUTTON_MAP_H
#define PF_EV_BUTTON_MAP_H

#include "event_decoder.h"

#define PF_EV_MAX_BINDINGS 32u
#define PF_EV_KEY_MAX 0x2ffu

int pf_ev_map_validate(
    const pf_ev_binding *bindings,
    unsigned count,
    uint32_t allowed_mask);

#endif
