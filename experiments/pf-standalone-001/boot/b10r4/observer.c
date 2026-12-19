/* Offline frontend only. Watch the no-X boundary from outside the core. */
#include "retro.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned keys, polls, frames, batches, queries, samples;
static bool rgb, short_audio;
static const unsigned select_key = 1u << 2, start_key = 1u << 3;

static void mark(const char *event)
{
    puts(event);
}

static bool environment(unsigned cmd, void *arg)
{
    assert(cmd == 10 && *(enum retro_pixel_format *)arg == RETRO_PIXEL_FORMAT_RGB565);
    return rgb;
}
static void poll(void) { ++polls; mark("callback poll"); }
static int16_t button(unsigned port, unsigned device, unsigned index, unsigned id)
{
    assert(port == 0 && device == 1 && index == 0 && (id == 2 || id == 3 || id == 8));
    ++queries;
    return (keys >> id) & 1;
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    assert(p && w == 640 && h == 480 && pitch == 1280);
    assert(((const uint16_t *)p)[0] == (rgb ? 0x10a2 : 0x0842));
    ++frames;
    mark("callback video");
}
static size_t audio(const int16_t *p, size_t n)
{
    assert(n == 800 && p[0] == 0 && p[1599] == 0);
    ++batches;
    mark("callback audio_batch");
    return short_audio ? 0 : n;
}
static void sample(int16_t l, int16_t r)
{
    assert(!l && !r);
    if (++samples % 800 == 0) mark("callback audio_sample x800");
}

#define BIND(name, result, ...) \
    result (*name)(__VA_ARGS__) = dlsym(lib, "retro_" #name); \
    assert(name != NULL)
#define OBSERVE(call) do { mark("enter " #call); call; mark("returned " #call); } while (0)

static void cycle(const char *file, unsigned i)
{
    /* Vary order, pixel format, first close callback and audio sink independently. */
    unsigned first = i & 1 ? start_key : select_key;
    unsigned second = first ^ select_key ^ start_key;
    unsigned sink = (i >> 3) & 3;
    rgb = i & 2;
    short_audio = sink == 1;
    printf("cycle %u first=%s rgb565=%d first_close=%s audio=%u\n", i,
           first == select_key ? "SELECT" : "START", rgb, i & 4 ? "deinit" : "unload", sink);
    mark("enter dlopen");
    void *lib = dlopen(file, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "%s\n", dlerror()); exit(1); }
    mark("returned dlopen");
    BIND(init, void, void);
    BIND(deinit, void, void);
    BIND(load_game, bool, const struct retro_game_info *);
    BIND(unload_game, void, void);
    BIND(run, void, void);
    BIND(set_environment, void, retro_environment_t);
    BIND(set_video_refresh, void, retro_video_refresh_t);
    BIND(set_input_poll, void, retro_input_poll_t);
    BIND(set_input_state, void, retro_input_state_t);
    BIND(set_audio_sample_batch, void, retro_audio_sample_batch_t);
    BIND(set_audio_sample, void, retro_audio_sample_t);
    set_environment(environment);
    set_video_refresh(video);
    set_input_poll(poll);
    set_input_state(button);
    set_audio_sample_batch(sink <= 1 ? audio : NULL);
    set_audio_sample(sink == 2 ? sample : NULL);
    frames = polls = queries = batches = samples = 0;
    OBSERVE(init());
    struct retro_game_info game = {.path = "synthetic.nes"};
    mark("enter load_game");
    assert(load_game(&game));
    mark("returned load_game");
    const unsigned seq[] = {0, first, first|second, first|second, second, 0};
    for (unsigned j = 0; j < sizeof seq / sizeof seq[0]; ++j) {
        keys = seq[j];
        unsigned last = queries;
        OBSERVE(run());
        assert(queries > last && frames == j+1 && polls == frames);
        assert(batches == (sink <= 1 ? frames : 0));
        assert(samples == (sink == 2 ? 800 * frames : 0));
    }
    unsigned last = queries;
    if (i & 4) {
        OBSERVE(deinit());
        OBSERVE(unload_game());
    } else {
        OBSERVE(unload_game());
        OBSERVE(deinit());
    }
    assert(queries == last && polls == 6 && frames == 6);
    assert(batches == (sink <= 1 ? 6u : 0u) && samples == (sink == 2 ? 4800u : 0u));
    mark("enter dlclose");
    if (dlclose(lib)) { fprintf(stderr, "%s\n", dlerror()); exit(1); }
    mark("returned dlclose");
}

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "r2") && strcmp(argv[1], "r3"))) return 2;
    setbuf(stdout, NULL);
#if defined(__mips__) || defined(__mips)
    const char *path = !strcmp(argv[1], "r2") ? "../b10r2/build/libemu_pocketforge.so" :
                                               "../b10r3/build/libemu_pocketforge.so";
#else
    const char *path = !strcmp(argv[1], "r2") ? "./build/r2.so" : "./build/r3.so";
#endif
    for (unsigned i = 0; i < 32; ++i) cycle(path, i);
    printf("[PASS] B10 R4 %s no-X mock frontend x32 through dlclose\n", argv[1]);
    return 0;
}
