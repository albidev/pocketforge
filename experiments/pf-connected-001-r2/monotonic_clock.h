#ifndef PF_MONOTONIC_CLOCK_H
#define PF_MONOTONIC_CLOCK_H
#include <stdint.h>
/* No wall-clock fallback. Return 0 and clear output on failure. */
int pf_monotonic_ms(uint64_t *out);
#endif
