#include "video_bridge.h"
#include "fb_blit.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320
#define H 240
#define PITCH (W + 8)
#define TW 640
#define TH 480

static uint16_t source[H][PITCH];
static uint32_t pixels[TW * TH];
static uint8_t framebuffer[TW * TH * 2];

int main(void)
{
    for (unsigned y = 0; y < H; ++y) {
        for (unsigned x = 0; x < W; ++x)
            source[y][x] = (uint16_t)(y * W + x);

        for (unsigned x = W; x < PITCH; ++x)
            source[y][x] = 0xdead;
    }

    pf_surface surface = {pixels, TW, TH, TW};

    assert(!pf_emu_video_rgb565_2x(
        source, W, H, sizeof source[0], &surface));

    for (unsigned y = 0; y < H; ++y) {
        for (unsigned x = 0; x < W; ++x) {
            size_t i = (size_t)y * 2 * TW + x * 2;

            assert(pixels[i] == pixels[i + 1]);
            assert(pixels[i] == pixels[i + TW]);
            assert(pixels[i] == pixels[i + TW + 1]);
        }
    }

    puts("[PASS] Exact 2x nearest-neighbor scaling");

    pf_fb_target target = {
        .memory = framebuffer,
        .size = sizeof framebuffer,
        .stride = TW * 2,
        .width = TW,
        .height = TH,
        .format = PF_FB_RGB565
    };

    assert(!pf_fb_blit(&target, &surface));

    for (unsigned y = 0; y < TH; ++y) {
        for (unsigned x = 0; x < TW; ++x) {
            size_t i = ((size_t)y * TW + x) * 2;

            uint16_t actual =
                (uint16_t)framebuffer[i] |
                ((uint16_t)framebuffer[i + 1] << 8);

            assert(actual == source[y / 2][x / 2]);
        }
    }

    puts("[PASS] All 65536 RGB565 values round-trip");
    puts("[PASS] Source pitch and padding respected");
    puts("[PASS] All 307200 destination pixels verified");

    assert(pf_emu_video_rgb565_2x(
        NULL, W, H, sizeof source[0], &surface));

    assert(pf_emu_video_rgb565_2x(
        source, W, H, 1, &surface));

    assert(pf_emu_video_rgb565_2x(
        source, W, H, SIZE_MAX, &surface));

    assert(pf_emu_video_rgb565_2x(
        source, W - 1, H, sizeof source[0], &surface));

    surface.stride = TW - 1;

    assert(pf_emu_video_rgb565_2x(
        source, W, H, sizeof source[0], &surface));

    puts("[PASS] Invalid video geometry rejected");

    return 0;
}
