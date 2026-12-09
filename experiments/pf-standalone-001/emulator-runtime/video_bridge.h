#ifndef PF_EMU_VIDEO_BRIDGE_H
#define PF_EMU_VIDEO_BRIDGE_H

#include "pf_graphics.h"
#include <stddef.h>

int pf_emu_video_rgb565_2x(
    const void *data,
    unsigned width,
    unsigned height,
    size_t pitch,
    pf_surface *target);

#endif
