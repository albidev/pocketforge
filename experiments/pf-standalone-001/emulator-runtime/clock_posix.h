#ifndef PF_EMU_CLOCK_POSIX_H
#define PF_EMU_CLOCK_POSIX_H

#include <stdint.h>

int pf_clock_now(uint64_t *now);
int pf_clock_sleep_until(uint64_t deadline);

#endif
