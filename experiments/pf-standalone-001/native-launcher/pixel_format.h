#ifndef PF_NATIVE_PIXEL_FORMAT_H
#define PF_NATIVE_PIXEL_FORMAT_H

#include <stdint.h>

static inline uint16_t pf_rgb565(uint32_t rgb)
{
    return (uint16_t)(
        (((rgb >> 19) & 31u) << 11) |
        (((rgb >> 10) & 63u) << 5) |
        ((rgb >> 3) & 31u)
    );
}

static inline uint32_t pf_xrgb8888(uint32_t rgb)
{
    return rgb & UINT32_C(0x00ffffff);
}

#endif
