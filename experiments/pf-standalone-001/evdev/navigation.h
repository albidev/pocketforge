#ifndef PF_EV_NAVIGATION_H
#define PF_EV_NAVIGATION_H

#include "event_decoder.h"
#include "controls.h"

typedef struct {
    pf_ev_decoder decoder;
    struct pf_nav nav;
} pf_ev_navigation;

int pf_ev_navigation_step(
    pf_ev_navigation *input,
    pf_ev_result result);

void pf_ev_navigation_resync(
    pf_ev_navigation *input,
    uint32_t state);

#endif
