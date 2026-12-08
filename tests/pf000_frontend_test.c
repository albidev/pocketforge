#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L
#include "pf000_abi.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) fail(#test, __LINE__); } while (0)
static void fail(const char *test, int line)
{
    fprintf(stderr, "pf000_frontend_test:%d: %s\n", line, test);
    exit(1);
}

#ifdef PF000_DLOPEN
#include <dlfcn.h>
/* Host test extension of GCC/Clang: keep the POSIX dlsym casts typed to the public API. */
#define ENTRIES(X) \
    X(api_version) X(set_environment) X(set_video_refresh) X(set_audio_sample) \
    X(set_audio_sample_batch) X(set_input_poll) X(set_input_state) X(init) X(deinit) \
    X(get_system_info) X(get_system_av_info) X(set_controller_port_device) X(reset) X(run) \
    X(serialize_size) X(serialize) X(unserialize) X(cheat_reset) X(cheat_set) X(load_game) \
    X(load_game_special) X(unload_game) X(get_region) X(get_memory_data) X(get_memory_size)
#define SLOT(name) static __typeof__(&retro_##name) fn_##name;
ENTRIES(SLOT)
#define API(name) fn_##name
static void *open_core(const char *path)
{
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle) fail(dlerror(), __LINE__);
#define BIND(name) \
    fn_##name = (__typeof__(fn_##name))dlsym(handle, "retro_" #name); \
    CHECK(fn_##name != NULL);
    ENTRIES(BIND)
    return handle;
}
#else
#define API(name) retro_##name
#endif

enum { VECTORS = 20 };
static unsigned masks[VECTORS];
static uint32_t hashes[VECTORS];
static unsigned mask, polls, videos, queried, logs, announcements, formats, log_requests;
static uint32_t digest;
static int16_t pressed = 1;
static bool expect_idle;
static bool format_ok, log_ok, no_game_ok, provide_logger;

static void logger(enum retro_log_level level, const char *fmt, ...)
{
    char message[32];
    CHECK(level == RETRO_LOG_INFO);
    va_list args;
    va_start(args, fmt);
    int size = vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);
    CHECK(size >= 0 && (size_t)size < sizeof(message));
    CHECK(strcmp(message, "PF-000 ready\n") == 0);
    logs++;
}

static bool environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        CHECK(*(const bool *)data);
        announcements++;
        return no_game_ok;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        CHECK(*(const enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_RGB565);
        formats++;
        return format_ok;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = provide_logger ? logger : NULL;
        log_requests++;
        return log_ok;
    default:
        fail("unknown environment command", __LINE__);
        return false;
    }
}

static void poll(void)
{
    CHECK(!expect_idle);
    polls++;
}

static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    CHECK(port == 0 && device == RETRO_DEVICE_JOYPAD && index == 0);
    CHECK(id <= RETRO_DEVICE_ID_JOYPAD_R3);
    CHECK(polls == videos + 1);
    CHECK(!(queried & (1u << id)));
    CHECK(queried == (1u << id) - 1u);
    queried |= 1u << id;
    return (mask & (1u << id)) ? pressed : 0;
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    CHECK(data && w == 320 && h == 240 && pitch == 640);
    CHECK(polls == videos + 1);
    const uint16_t *pixels = data;
    digest = UINT32_C(2166136261);
    for (size_t i = 0; i < w * h; i++) {
        digest = (digest ^ (pixels[i] & 255u)) * UINT32_C(16777619);
        digest = (digest ^ (pixels[i] >> 8)) * UINT32_C(16777619);
    }
    videos++;
}

static void sample(int16_t left, int16_t right)
{
    (void)left;
    (void)right;
    fail("silent core sent audio", __LINE__);
}

static size_t batch(const int16_t *data, size_t frames)
{
    (void)data;
    (void)frames;
    fail("silent core sent an audio batch", __LINE__);
    return 0;
}

static void load_vectors(const char *directory)
{
    char path[1024];
    int size = snprintf(path, sizeof(path), "%s/frames.txt", directory);
    CHECK(size >= 0 && (size_t)size < sizeof(path));
    FILE *file = fopen(path, "r");
    CHECK(file != NULL);
    for (unsigned i = 0; i < VECTORS; i++) {
        CHECK(fscanf(file, "%x %" SCNx32, &masks[i], &hashes[i]) == 2);
    }
    char extra;
    CHECK(fscanf(file, " %c", &extra) == EOF && !ferror(file));
    CHECK(fclose(file) == 0);
}

static void run_frame(unsigned buttons, uint32_t expected, bool joypad)
{
    unsigned before = videos;
    mask = buttons;
    queried = 0;
    API(run)();
    CHECK(queried == (joypad ? 65535u : 0u));
    CHECK(videos == before + 1 && polls == videos);
    CHECK(digest == expected);
}

static void idle(void)
{
    unsigned before = videos;
    expect_idle = true;
    API(run)();
    expect_idle = false;
    CHECK(videos == before && polls == before);
}

static void configure(void)
{
    API(set_environment)(environment);
    API(set_video_refresh)(video);
    API(set_input_poll)(poll);
    API(set_input_state)(input);
    API(set_audio_sample)(sample);
    API(set_audio_sample_batch)(batch);
}

static void metadata(void)
{
    struct retro_system_info info;
    struct retro_system_av_info av;
    API(get_system_info)(&info);
    API(get_system_av_info)(&av);
    CHECK(API(api_version)() == 1 && API(get_region)() == RETRO_REGION_NTSC);
    CHECK(strcmp(info.library_name, "PF-000") == 0 && strcmp(info.library_version, "1") == 0);
    CHECK(strcmp(info.valid_extensions, "") == 0 && !info.need_fullpath && !info.block_extract);
    CHECK(av.geometry.base_width == 320 && av.geometry.base_height == 240);
    CHECK(av.geometry.max_width == 320 && av.geometry.max_height == 240);
    CHECK(av.geometry.aspect_ratio == 4.0f / 3.0f);
    CHECK(av.timing.fps == 60.0 && av.timing.sample_rate == 48000.0);
    CHECK(API(serialize_size)() == 0 && !API(serialize)(NULL, 0) && !API(unserialize)(NULL, 0));
    const unsigned memory_ids[] = {
        RETRO_MEMORY_SAVE_RAM, RETRO_MEMORY_RTC, RETRO_MEMORY_SYSTEM_RAM, RETRO_MEMORY_VIDEO_RAM,
        RETRO_MEMORY_ROM, RETRO_MEMORY_ROM + 1, RETRO_MEMORY_MASK, RETRO_MEMORY_MASK + 1
    };
    for (size_t i = 0; i < sizeof(memory_ids) / sizeof(memory_ids[0]); i++) {
        CHECK(API(get_memory_data)(memory_ids[i]) == NULL);
        CHECK(API(get_memory_size)(memory_ids[i]) == 0);
    }
    API(cheat_reset)();
    API(cheat_set)(0, true, "synthetic");
}

static void reject_content(void)
{
    struct retro_game_info game = {0};
    CHECK(!API(load_game)(&game));
    CHECK(!API(load_game_special)(1, &game, 1));
}

static void lifecycle(void)
{
    const unsigned devices[] = {0, 2, 255, RETRO_DEVICE_JOYPAD};
    unsigned starting_logs = logs;
    configure();
    API(init)();
    CHECK(logs == starting_logs + (log_ok && provide_logger));
    format_ok = false;
    CHECK(!API(load_game)(NULL));
    idle();
    API(reset)();
    reject_content();
    API(unload_game)();
    idle();
    format_ok = true;
    CHECK(API(load_game)(NULL));
    reject_content();
    for (unsigned i = 0; i < VECTORS; i++) run_frame(masks[i], hashes[i], true);
    for (unsigned i = 0; i < sizeof(devices) / sizeof(devices[0]); i++) {
        API(set_controller_port_device)(0, devices[i]);
        API(set_controller_port_device)(1, 0);
        API(reset)();
        run_frame(0, hashes[0], devices[i] == RETRO_DEVICE_JOYPAD);
    }
    API(set_controller_port_device)(0, 0);
    API(unload_game)();
    idle();
    CHECK(API(load_game)(NULL));
    run_frame(0, hashes[0], false);
    /* A second successful load restarts the counter. */
    CHECK(API(load_game)(NULL));
    run_frame(0, hashes[0], false);
    API(deinit)();
    idle();
    CHECK(!API(load_game)(NULL));
    API(init)();
    CHECK(logs == starting_logs + (log_ok && provide_logger));
    API(deinit)();
}

enum event { LOAD, CONTENT, SPECIAL, FORMAT_DENIED, RESET, RUN, UNLOAD, DEINIT, EVENTS };

static void lifecycle_matrix(void)
{
    struct retro_game_info game = {0};
    log_ok = false;
    for (unsigned active = 0; active < 2; active++) {
        for (enum event event = LOAD; event < EVENTS; event++) {
            configure();
            API(init)();
            format_ok = true;
            if (active) {
                CHECK(API(load_game)(NULL));
                run_frame(0, hashes[0], true);
            }
            bool remains_active = active;
            unsigned next = active;
            switch (event) {
            case LOAD:
                CHECK(API(load_game)(NULL));
                remains_active = true;
                next = 0;
                break;
            case CONTENT:
                CHECK(!API(load_game)(&game));
                break;
            case SPECIAL:
                CHECK(!API(load_game_special)(1, &game, 1));
                break;
            case FORMAT_DENIED:
                format_ok = false;
                CHECK(!API(load_game)(NULL));
                break;
            case RESET:
                API(reset)();
                next = 0;
                break;
            case RUN:
                if (active) {
                    run_frame(masks[next], hashes[next], true);
                    next++;
                } else {
                    idle();
                }
                break;
            case UNLOAD:
                API(unload_game)();
                remains_active = false;
                break;
            case DEINIT:
                API(deinit)();
                remains_active = false;
                break;
            case EVENTS:
                fail("event count", __LINE__);
            }
            if (remains_active) {
                run_frame(masks[next], hashes[next], true);
            } else {
                idle();
            }
            API(unload_game)();
            API(deinit)();
        }
    }
}

static void callback_changes(void)
{
    configure();
    format_ok = true;
    CHECK(API(load_game)(NULL));
    run_frame(masks[0], hashes[0], true);
    API(set_video_refresh)(NULL);
    idle();
    API(set_video_refresh)(video);
    run_frame(masks[1], hashes[1], true);
    API(set_input_poll)(NULL);
    idle();
    API(set_input_poll)(poll);
    run_frame(masks[2], hashes[2], true);
    API(set_input_state)(NULL);
    idle();
    API(set_input_state)(input);
    run_frame(masks[3], hashes[3], true);
    API(deinit)();

    enum { VIDEO = 1, POLL = 2, INPUT = 4 };
    const unsigned early[] = {
        0, VIDEO, POLL, INPUT, VIDEO | POLL, VIDEO | INPUT, POLL | INPUT, VIDEO | POLL | INPUT
    };
    for (size_t i = 0; i < sizeof(early) / sizeof(early[0]); i++) {
        API(set_environment)(environment);
        if (early[i] & VIDEO) API(set_video_refresh)(video);
        if (early[i] & POLL) API(set_input_poll)(poll);
        if (early[i] & INPUT) API(set_input_state)(input);
        unsigned before_init = log_requests;
        API(init)();
        CHECK(log_requests == before_init + 1);
        unsigned before = formats;
        CHECK(API(load_game)(NULL));
        CHECK(formats == before + 1);
        if (!(early[i] & VIDEO)) {
            idle();
            API(set_video_refresh)(video);
        }
        if (!(early[i] & POLL)) {
            idle();
            API(set_input_poll)(poll);
        }
        if (!(early[i] & INPUT)) {
            idle();
            API(set_input_state)(input);
        }
        run_frame(masks[0], hashes[0], true);
        API(deinit)();
    }
}

/* After deinit a stale environment would permit load, other stale callbacks would permit run. */
static void callback_lifetime(void)
{
    format_ok = true;
    for (unsigned missing = 0; missing < 4; missing++) {
        configure();
        API(deinit)();
        if (missing != 0) API(set_environment)(environment);
        if (missing != 1) API(set_video_refresh)(video);
        if (missing != 2) API(set_input_poll)(poll);
        if (missing != 3) API(set_input_state)(input);
        CHECK(API(load_game)(NULL) == (missing != 0));
        idle();
    }
    API(set_environment)(NULL);
    API(init)();
    API(deinit)();
}

int main(int argc, char **argv)
{
#ifdef PF000_DLOPEN
    CHECK(argc == 3);
    void *handle = open_core(argv[2]);
#else
    CHECK(argc == 2);
#endif
    load_vectors(argv[1]);
    metadata();
    for (unsigned bits = 0; bits < 8; bits++) {
        log_ok = (bits & 1u) != 0;
        provide_logger = (bits & 2u) != 0;
        no_game_ok = (bits & 4u) != 0;
        pressed = (bits & 1u) ? 1 : -7;
        lifecycle();
    }
    CHECK(announcements == 8 && log_requests == 8 && logs == 2);
    CHECK(formats == 32);
    lifecycle_matrix();
    unsigned before_delayed = log_requests;
    callback_changes();
    CHECK(log_requests == before_delayed + 8);
    callback_lifetime();
#ifdef PF000_DLOPEN
    CHECK(dlclose(handle) == 0);
#endif
    printf("PF-000: %u frames, %u polls, %d frozen vectors, %u logs\n",
           videos, polls, VECTORS, logs);
    printf("PF-000: 2 states x %d events, 4 callback lifetime checks\n", EVENTS);
    return 0;
}
