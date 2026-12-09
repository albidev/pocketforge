#ifndef PF_NATIVE_FB_BLIT_H
#define PF_NATIVE_FB_BLIT_H

#include "pf_graphics.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PF_FB_RGB565,
    PF_FB_XRGB8888
} pf_fb_format;

typedef struct {
    uint8_t *memory;
    size_t size;
    size_t stride;
    unsigned width;
    unsigned height;
    unsigned xoffset;
    unsigned yoffset;
    pf_fb_format format;
} pf_fb_target;

int pf_fb_blit(
    const pf_fb_target *target,
    const pf_surface *source);

#endif
