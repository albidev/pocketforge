#include "frame_clock.h"

void pf_frame_clock_init(
    pf_frame_clock *clock,
    uint64_t now)
{
    clock->deadline = now;
    clock->remainder = 0;
}

int pf_frame_clock_advance(
    pf_frame_clock *clock)
{
    uint64_t delta = UINT64_C(16666666);
    uint32_t remainder = clock->remainder + 40;

    if (remainder >= 60) {
        ++delta;
        remainder -= 60;
    }

    if (clock->deadline > UINT64_MAX - delta)
        return -1;

    clock->deadline += delta;
    clock->remainder = remainder;

    return 0;
}

uint64_t pf_frame_clock_wait(
    const pf_frame_clock *clock,
    uint64_t now)
{
    return now < clock->deadline
        ? clock->deadline - now
        : 0;
}
