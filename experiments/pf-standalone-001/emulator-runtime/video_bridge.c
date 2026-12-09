#include "video_bridge.h"
#include <stdint.h>
#include <string.h>

static uint32_t expand_rgb565(uint16_t p)
{
    uint32_t r = (p >> 11) & 31u;
    uint32_t g = (p >> 5) & 63u;
    uint32_t b = p & 31u;

    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);

    return (r << 16) | (g << 8) | b;
}

int pf_emu_video_rgb565_2x(
    const void *data,
    unsigned width,
    unsigned height,
    size_t pitch,
    pf_surface *target)
{
    if (!data || !target || !target->pixels ||
        width != 320 || height != 240 ||
        pitch < width * sizeof(uint16_t) ||
        pitch > SIZE_MAX / height ||
        target->width != 640 ||
        target->height != 480 ||
        target->stride < 640 ||
        (size_t)target->stride > SIZE_MAX / sizeof(uint32_t) / 480)
        return -1;

    const uint8_t *source = data;

    for (unsigned y = 0; y < height; ++y) {
        const uint8_t *row = source + y * pitch;

        uint32_t *top =
            target->pixels + (size_t)(y * 2) * target->stride;

        uint32_t *bottom = top + target->stride;

        for (unsigned x = 0; x < width; ++x) {
            uint16_t pixel;

            memcpy(&pixel, row + x * 2, sizeof pixel);

            uint32_t color = expand_rgb565(pixel);

            top[x * 2] = color;
            top[x * 2 + 1] = color;
            bottom[x * 2] = color;
            bottom[x * 2 + 1] = color;
        }
    }

    return 0;
}
