#include "libretro.h"
#include "video_bridge.h"
#include "gamepad_bridge.h"
#include "audio_bridge.h"
#include "frame_clock.h"
#include "clock_posix.h"
#include <string.h>
#include "fb_blit.h"

#include <stdio.h>
#include <inttypes.h>
#include <assert.h>

static bool no_game;
static bool rgb565;
static unsigned frames;
static unsigned polls;
static unsigned errors;
static uint16_t buttons;
static pf_audio_buffer audio;
static size_t dropped_audio;
static uint32_t native_buttons;

static const unsigned physical[14] = {
    14, 15, 0, 3, 4, 6, 7,
    5, 13, 12, 10, 11, 8, 9
};
static uint32_t hash;
static uint32_t framebuffer_hash;

static uint32_t scaled[640 * 480];
static uint8_t framebuffer[640 * 480 * 2];

static pf_surface surface = {
    scaled, 640, 480, 640
};

static pf_fb_target target = {
    .memory = framebuffer,
    .size = sizeof framebuffer,
    .stride = 640 * 2,
    .width = 640,
    .height = 480,
    .format = PF_FB_RGB565
};

static bool environment(unsigned cmd, void *data)
{
    if (!data)
        return false;

    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        no_game = *(const bool *)data;
        return true;

    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        rgb565 =
            *(const enum retro_pixel_format *)data ==
            RETRO_PIXEL_FORMAT_RGB565;

        return rgb565;

    default:
        return false;
    }
}

static void video(const void *data,
                  unsigned width,
                  unsigned height,
                  size_t pitch)
{
    if (!data || !rgb565 ||
        width != 320 || height != 240 ||
        pitch != width * sizeof(uint16_t)) {
        ++errors;
        return;
    }

    const uint16_t *pixels = data;

    hash = UINT32_C(2166136261);

    for (size_t i = 0; i < width * height; ++i) {
        uint16_t p = pixels[i];

        hash ^= p & 255u;
        hash *= UINT32_C(16777619);

        hash ^= p >> 8;
        hash *= UINT32_C(16777619);
    }

    if (pf_emu_video_rgb565_2x(
            data, width, height, pitch, &surface) ||
        pf_fb_blit(&target, &surface)) {
        ++errors;
        return;
    }

    for (unsigned y = 0; y < 480; ++y) {
        for (unsigned x = 0; x < 640; ++x) {
            size_t i = ((size_t)y * 640 + x) * 2;

            uint16_t actual =
                (uint16_t)framebuffer[i] |
                ((uint16_t)framebuffer[i + 1] << 8);

            assert(actual ==
                pixels[(y / 2) * width + x / 2]);
        }
    }

    framebuffer_hash = UINT32_C(2166136261);

    for (size_t i = 0; i < sizeof framebuffer; ++i) {
        framebuffer_hash ^= framebuffer[i];
        framebuffer_hash *= UINT32_C(16777619);
    }

    /* Verify every rendered joypad indicator. */
    for (unsigned id = 0; id < 16; ++id) {
        unsigned x = 2 * (4 + 20 * id);
        unsigned y = 2 * 144;

        uint16_t expected =
            (buttons & (1u << id)) ? 0xffff : 0;

        for (unsigned dy = 0; dy < 32; ++dy) {
            for (unsigned dx = 0; dx < 32; ++dx) {
                size_t offset =
                    ((size_t)(y + dy) * 640 + x + dx) * 2;

                uint16_t actual =
                    (uint16_t)framebuffer[offset] |
                    ((uint16_t)framebuffer[offset + 1] << 8);

                assert(actual == expected);
            }
        }
    }

    ++frames;
}

static void input_poll(void)
{
    buttons = pf_emu_gamepad_mask(native_buttons);
    ++polls;
}

static int16_t input_state(
    unsigned port,
    unsigned device,
    unsigned index,
    unsigned id)
{
    return pf_emu_gamepad_state(
        buttons, port, device, index, id);
}

static void audio_sample(int16_t left, int16_t right)
{
    int16_t samples[2] = {left, right};

    if (pf_audio_write(&audio, samples, 1) != 1)
        ++dropped_audio;
}

static size_t audio_batch(
    const int16_t *data,
    size_t count)
{
    return pf_audio_write(&audio, data, count);
}

int main(int argc, char **argv)
{
    bool paced = argc == 2 &&
                 !strcmp(argv[1], "--paced");

    if (argc != 1 && !paced)
        return 2;
    assert(retro_api_version() == RETRO_API_VERSION);

    retro_set_environment(environment);
    retro_set_video_refresh(video);
    retro_set_input_poll(input_poll);
    retro_set_input_state(input_state);
    retro_set_audio_sample(audio_sample);
    retro_set_audio_sample_batch(audio_batch);

    assert(no_game);

    pf_audio_reset(&audio);
    dropped_audio = 0;

    /* Exercise both callbacks independently of PF-000. */
    audio_sample(123, -456);

    const int16_t batch[4] = {10, -20, 30, -40};
    int16_t received[6] = {0};

    assert(audio_batch(batch, 2) == 2);
    assert(pf_audio_read(&audio, received, 3) == 3);

    assert(received[0] == 123);
    assert(received[1] == -456);

    for (unsigned i = 0; i < 4; ++i)
        assert(received[i + 2] == batch[i]);

    assert(!audio.count);
    assert(!dropped_audio);

    puts("[PASS] Libretro audio callback integration");

    retro_init();

    struct retro_system_info info = {0};
    struct retro_system_av_info av = {0};

    retro_get_system_info(&info);

    assert(info.library_name);
    assert(!info.need_fullpath);

    assert(retro_load_game(NULL));
    assert(rgb565);

    retro_get_system_av_info(&av);

    assert(av.geometry.base_width == 320);
    assert(av.geometry.base_height == 240);
    assert(av.timing.fps == 60.0);
    assert(av.timing.sample_rate == 48000.0);

    retro_set_controller_port_device(
        0, RETRO_DEVICE_JOYPAD);

    printf("Core: %s %s\n",
           info.library_name,
           info.library_version);

    puts("[PASS] Libretro API and core initialization");
    puts("[PASS] No-content loading");
    puts("[PASS] RGB565 negotiation");

    for (unsigned i = 0; i < 16; ++i) {
        native_buttons = i < 14
            ? UINT32_C(1) << physical[i]
            : 0;

        retro_run();

        assert(frames == i + 1);
        assert(polls == i + 1);
        assert(!errors);

        printf("%02u %04x %08" PRIx32 "\n",
               i, (unsigned)buttons, hash);

        printf("FB %02u %08" PRIx32 "\n",
               i, framebuffer_hash);
    }

    uint32_t last = hash;

    retro_reset();
    native_buttons = UINT32_C(1) << physical[0];

    retro_run();

    assert(frames == 17);
    assert(hash != last);

    puts("[PASS] Core reset");
    puts("[PASS] Native gamepad-to-framebuffer parity");
    puts("[PASS] Core-to-framebuffer pixel parity");
    puts("[PASS] Full framebuffer hashes generated");


    unsigned before = frames;

    native_buttons =
        (UINT32_C(1) << 13) |
        (UINT32_C(1) << 14);

    retro_run();

    assert(buttons == 0x0101);
    assert(frames == before + 1);

    puts("[PASS] Core receives A+B simultaneously");

    native_buttons =
        (UINT32_C(1) << 4) |
        (UINT32_C(1) << 13);

    for (unsigned i = 0; i < 120; ++i) {
        retro_run();
        assert(buttons == 0x0110);
    }

    assert(frames == before + 121);

    puts("[PASS] Core receives held D-pad+A for 120 frames");

    native_buttons = UINT32_C(1) << 16;

    retro_run();

    assert(!buttons);

    puts("[PASS] FN not exposed to core");

    native_buttons = 0;

    retro_run();

    assert(!buttons);
    assert(!errors);

    puts("[PASS] Core receives neutral input");

    if (paced) {
        uint64_t now;
        pf_frame_clock clock;

        assert(!pf_clock_now(&now));

        pf_frame_clock_init(&clock, now);

        unsigned initial_frames = frames;

        for (unsigned i = 0; i < 60; ++i) {
            assert(!pf_frame_clock_advance(&clock));

            retro_run();

            assert(!pf_clock_sleep_until(
                clock.deadline));
        }

        assert(frames == initial_frames + 60);
        assert(!errors);

        puts("[PASS] 60 paced Libretro frames");
    }

    unsigned final_frames = frames;

    retro_unload_game();

    retro_run();

    assert(frames == final_frames);

    retro_deinit();

    assert(!audio.count);
    assert(!dropped_audio);

    pf_audio_reset(&audio);

    puts("[PASS] Audio lifecycle cleanup");

    puts("[PASS] Core unload and deinitialization");
    puts("[PASS] Standalone core lifecycle");

    return fflush(stdout) ? 1 : 0;
}
