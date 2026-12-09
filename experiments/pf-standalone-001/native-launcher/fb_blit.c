#include "fb_blit.h"
#include "pixel_format.h"

int pf_fb_blit(
    const pf_fb_target *t,
    const pf_surface *s)
{
    if (!t || !s || !t->memory || !s->pixels)
        return -1;

    if (s->width <= 0 || s->height <= 0 ||
        s->stride < s->width)
        return -1;

    if ((unsigned)s->width != t->width ||
        (unsigned)s->height != t->height)
        return -1;

    size_t bpp;

    switch (t->format) {
    case PF_FB_RGB565:
        bpp = 2;
        break;
    case PF_FB_XRGB8888:
        bpp = 4;
        break;
    default:
        return -1;
    }

    uint64_t row_end =
        ((uint64_t)t->xoffset + t->width) * bpp;

    if (!t->stride || row_end > t->stride)
        return -1;

    uint64_t last_row =
        (uint64_t)t->yoffset + t->height - 1u;

    if (row_end > t->size ||
        last_row > (t->size - row_end) / t->stride)
        return -1;

    if ((size_t)s->height >
        SIZE_MAX / sizeof(uint32_t) / (size_t)s->stride)
        return -1;

    for (unsigned y = 0; y < t->height; ++y) {
        uint8_t *dst = t->memory +
            ((size_t)t->yoffset + y) * t->stride +
            (size_t)t->xoffset * bpp;

        const uint32_t *src =
            s->pixels + (size_t)y * s->stride;

        for (unsigned x = 0; x < t->width; ++x) {
            uint32_t value =
                t->format == PF_FB_RGB565
                ? pf_rgb565(src[x])
                : pf_xrgb8888(src[x]);

            for (size_t i = 0; i < bpp; ++i)
                dst[(size_t)x * bpp + i] =
                    (uint8_t)(value >> (8u * i));
        }
    }

    return 0;
}
