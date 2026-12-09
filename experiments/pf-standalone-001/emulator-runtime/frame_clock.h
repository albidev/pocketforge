#ifndef PF_EMU_FRAME_CLOCK_H
#define PF_EMU_FRAME_CLOCK_H

#include <stdint.h>

typedef struct {
    uint64_t deadline;
    uint32_t remainder;
} pf_frame_clock;

void pf_frame_clock_init(
    pf_frame_clock *clock,
    uint64_t now);

int pf_frame_clock_advance(
    pf_frame_clock *clock);

uint64_t pf_frame_clock_wait(
    const pf_frame_clock *clock,
    uint64_t now);

#endif
