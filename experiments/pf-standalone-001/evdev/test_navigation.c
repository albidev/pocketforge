#include "navigation.h"
#include <assert.h>
#include <stdio.h>

static int frame(
    pf_ev_navigation *input,
    uint32_t state)
{
    input->decoder.pending = state;
    input->decoder.committed = state;

    return pf_ev_navigation_step(
        input, PF_EV_FRAME);
}

int main(void)
{
    pf_ev_navigation input = {0};

    const unsigned bits[] = {
        4, 6, 7, 5, 13, 14, 15, 10, 11
    };

    assert(frame(&input, 1u << 13) == PF_NAV_NONE);
    puts("[PASS] Initial held button suppressed");

    for (unsigned i = 0; i < 9; ++i) {
        assert(frame(&input, 0) == PF_NAV_NONE);
        assert(frame(&input, 1u << bits[i]) == (int)i);

        for (unsigned j = 0; j < 120; ++j)
            assert(frame(&input, 1u << bits[i])
                   == PF_NAV_NONE);
    }

    puts("[PASS] All 9 navigation actions");
    puts("[PASS] Held button suppression");

    frame(&input, 0);

    assert(frame(&input, (1u << 4) | (1u << 6))
           == PF_NAV_NONE);

    assert(frame(&input, 1u << 4) == PF_NAV_NONE);

    puts("[PASS] Ambiguous chord suppression");

    frame(&input, 0);

    assert(frame(&input, (1u << 16) | (1u << 13))
           == PF_NAV_NONE);

    assert(frame(&input, 1u << 13) == PF_NAV_NONE);

    puts("[PASS] FN suppression");

    frame(&input, 0);

    assert(frame(&input, (1u << 0) | (1u << 3))
           == PF_NAV_NONE);

    puts("[PASS] SELECT+START reserved");

    frame(&input, 0);

    input.decoder.dropped = 1;

    assert(pf_ev_navigation_step(&input, PF_EV_IDLE)
           == PF_NAV_NONE);

    assert(!input.nav.armed);

    puts("[PASS] Dropped event disarms navigation");

    pf_ev_navigation_resync(&input, 1u << 13);

    assert(frame(&input, 1u << 13) == PF_NAV_NONE);

    assert(frame(&input, 0) == PF_NAV_NONE);

    assert(frame(&input, 1u << 13) == 4);

    puts("[PASS] Held state resynchronization");

    pf_ev_navigation_resync(&input, 0);

    assert(frame(&input, 1u << 13) == 4);

    puts("[PASS] Neutral state resynchronization");

    frame(&input, 0);

    assert(pf_ev_navigation_step(&input, PF_EV_ERROR)
           == PF_NAV_NONE);

    assert(frame(&input, 1u << 13) == PF_NAV_NONE);

    puts("[PASS] Error disarms navigation");

    puts("[PASS] EV05 navigation regression 10/10");
    return 0;
}
