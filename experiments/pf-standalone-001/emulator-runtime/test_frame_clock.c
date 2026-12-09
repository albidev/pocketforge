#include "frame_clock.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    pf_frame_clock clock;

    pf_frame_clock_init(&clock, 0);

    assert(!pf_frame_clock_advance(&clock));
    assert(clock.deadline == 16666666);

    assert(!pf_frame_clock_advance(&clock));
    assert(clock.deadline == 33333333);

    assert(!pf_frame_clock_advance(&clock));
    assert(clock.deadline == 50000000);

    puts("[PASS] Fractional nanosecond accumulation");

    pf_frame_clock_init(&clock, 0);

    for (unsigned i = 0; i < 60; ++i)
        assert(!pf_frame_clock_advance(&clock));

    assert(clock.deadline == UINT64_C(1000000000));

    puts("[PASS] Exact 60 FPS over one second");

    pf_frame_clock_init(&clock, 0);

    for (unsigned i = 0; i < 216000; ++i)
        assert(!pf_frame_clock_advance(&clock));

    assert(clock.deadline ==
           UINT64_C(3600000000000));

    puts("[PASS] Zero arithmetic drift over one hour");

    pf_frame_clock_init(&clock, 1000000000);

    assert(!pf_frame_clock_advance(&clock));

    assert(pf_frame_clock_wait(
        &clock, 1005000000) == 11666666);

    puts("[PASS] Core execution time compensated");

    assert(!pf_frame_clock_wait(
        &clock, clock.deadline));

    assert(!pf_frame_clock_wait(
        &clock, clock.deadline + 1000000));

    puts("[PASS] Late frame does not underflow");

    pf_frame_clock_init(&clock, UINT64_MAX - 10);

    assert(pf_frame_clock_advance(&clock) == -1);
    assert(clock.deadline == UINT64_MAX - 10);
    assert(clock.remainder == 0);

    puts("[PASS] Deadline overflow rejected");

    return 0;
}
