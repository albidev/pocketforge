#define _POSIX_C_SOURCE 200809L

#include "clock_posix.h"

#include <time.h>
#include <errno.h>

#define NS UINT64_C(1000000000)

int pf_clock_now(uint64_t *now)
{
    struct timespec ts;

    if (!now) {
        errno = EINVAL;
        return -1;
    }

    if (clock_gettime(CLOCK_MONOTONIC, &ts))
        return -1;

    if (ts.tv_sec < 0 ||
        ts.tv_nsec < 0 ||
        ts.tv_nsec >= 1000000000L ||
        (uint64_t)ts.tv_sec >
            (UINT64_MAX - (uint64_t)ts.tv_nsec) / NS) {
        errno = EOVERFLOW;
        return -1;
    }

    *now = (uint64_t)ts.tv_sec * NS +
           (uint64_t)ts.tv_nsec;

    return 0;
}

int pf_clock_sleep_until(uint64_t deadline)
{
    for (;;) {
        uint64_t now;

        if (pf_clock_now(&now))
            return -1;

        if (now >= deadline)
            return 0;

        uint64_t remaining = deadline - now;

        /* Bounded sleep, compatible with 32-bit time_t. */
        if (remaining > NS)
            remaining = NS;

        struct timespec delay = {
            .tv_sec = (time_t)(remaining / NS),
            .tv_nsec = (long)(remaining % NS)
        };

        if (nanosleep(&delay, NULL) &&
            errno != EINTR)
            return -1;
    }
}
