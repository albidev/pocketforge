#include "clock_posix.h"
#include "frame_clock.h"

#include <assert.h>
#include <stdio.h>
#include <errno.h>

int main(void)
{
    uint64_t start, now, previous;

    assert(!pf_clock_now(&start));

    previous = start;

    for (unsigned i = 0; i < 1000; ++i) {
        assert(!pf_clock_now(&now));
        assert(now >= previous);
        previous = now;
    }

    puts("[PASS] Monotonic clock ordering");

    assert(!pf_clock_sleep_until(start));

    puts("[PASS] Expired deadline returns immediately");

    assert(!pf_clock_now(&start));

    pf_frame_clock clock;

    pf_frame_clock_init(&clock, start);

    for (unsigned i = 0; i < 60; ++i) {
        assert(!pf_frame_clock_advance(&clock));

        assert(!pf_clock_sleep_until(clock.deadline));

        assert(!pf_clock_now(&now));
        assert(now >= clock.deadline);
    }

    assert(clock.deadline - start ==
           UINT64_C(1000000000));

    puts("[PASS] 60 real monotonic deadlines");
    puts("[PASS] No premature frame wakeup");

    errno = 0;

    assert(pf_clock_now(NULL) == -1);
    assert(errno == EINVAL);

    puts("[PASS] Invalid clock argument rejected");

    return 0;
}
