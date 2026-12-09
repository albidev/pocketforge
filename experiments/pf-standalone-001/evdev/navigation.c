#include "navigation.h"

int pf_ev_navigation_step(
    pf_ev_navigation *input,
    pf_ev_result result)
{
    if (!input)
        return PF_NAV_NONE;

    if (input->decoder.dropped ||
        result == PF_EV_RESYNC ||
        result == PF_EV_ERROR) {
        input->nav = (struct pf_nav){0};
        return PF_NAV_NONE;
    }

    if (result != PF_EV_FRAME)
        return PF_NAV_NONE;

    return pf_nav_step(
        &input->nav,
        true,
        input->decoder.committed,
        0);
}

void pf_ev_navigation_resync(
    pf_ev_navigation *input,
    uint32_t state)
{
    if (!input)
        return;

    pf_ev_resync(&input->decoder, state);

    input->nav = (struct pf_nav){0};

    /* Observe the recovered state without dispatching. */
    (void)pf_nav_step(&input->nav, true, state, 0);
}
