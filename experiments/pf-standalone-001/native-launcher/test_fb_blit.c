#include "fb_blit.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t pixels[] = {
        0xff0000, 0x00ff00, 0,
        0x0000ff, 0xffffff, 0
    };

    pf_surface source = {pixels, 2, 2, 3};

    uint8_t memory[64];
    memset(memory, 0xaa, sizeof memory);

    pf_fb_target target = {
        .memory = memory,
        .size = sizeof memory,
        .stride = 16,
        .width = 2,
        .height = 2,
        .xoffset = 1,
        .yoffset = 1,
        .format = PF_FB_RGB565
    };

    assert(pf_fb_blit(&target, &source) == 0);

    const uint8_t expected565[] = {
        0x00, 0xf8, 0xe0, 0x07
    };

    const uint8_t expected565_row2[] = {
        0x1f, 0x00, 0xff, 0xff
    };

    assert(!memcmp(memory + 18, expected565, 4));
    assert(!memcmp(memory + 34, expected565_row2, 4));

    for (size_t i = 0; i < sizeof memory; ++i) {
        if ((i >= 18 && i < 22) ||
            (i >= 34 && i < 38))
            continue;

        assert(memory[i] == 0xaa);
    }

    puts("[PASS] RGB565 stride, offset and padding");

    memset(memory, 0xaa, sizeof memory);
    target.format = PF_FB_XRGB8888;

    assert(pf_fb_blit(&target, &source) == 0);

    const uint8_t expected8888[] = {
        0x00, 0x00, 0xff, 0x00,
        0x00, 0xff, 0x00, 0x00
    };

    const uint8_t expected8888_row2[] = {
        0xff, 0x00, 0x00, 0x00,
        0xff, 0xff, 0xff, 0x00
    };

    assert(!memcmp(memory + 20, expected8888, 8));
    assert(!memcmp(memory + 36, expected8888_row2, 8));

    for (size_t i = 0; i < sizeof memory; ++i) {
        if ((i >= 20 && i < 28) ||
            (i >= 36 && i < 44))
            continue;

        assert(memory[i] == 0xaa);
    }

    puts("[PASS] XRGB8888 stride, offset and padding");

    uint8_t snapshot[64];
    memcpy(snapshot, memory, sizeof memory);

    target.size = 43;
    assert(pf_fb_blit(&target, &source) == -1);

    target.size = sizeof memory;
    target.stride = 4;
    assert(pf_fb_blit(&target, &source) == -1);

    target.stride = 16;
    target.width = 3;
    assert(pf_fb_blit(&target, &source) == -1);

    target.width = 2;
    target.yoffset = UINT32_MAX;
    assert(pf_fb_blit(&target, &source) == -1);

    target.yoffset = 1;
    target.format = (pf_fb_format)99;
    assert(pf_fb_blit(&target, &source) == -1);

    target.format = PF_FB_RGB565;
    source.stride = 1;
    assert(pf_fb_blit(&target, &source) == -1);

    assert(!memcmp(memory, snapshot, sizeof memory));

    puts("[PASS] Invalid geometry rejected: 6/6");
    puts("[PASS] Rejected operations preserve memory");

    return 0;
}
