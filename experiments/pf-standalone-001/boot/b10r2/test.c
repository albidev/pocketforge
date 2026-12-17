/* Exercise the exact shared callbacks. Stock menu internals are unavailable. */
#include "../b10/core.c"
#include <assert.h>
#include <string.h>
#include <unistd.h>

#ifdef B10_R3
#define EXPECTED_STATE B10_FILE_OK
#define EXPECTED_LABEL "FILE MATCH"
#define RESULT_FRAME "build/match.rgb565"
#else
#define EXPECTED_STATE B10_SIMULATED
#define EXPECTED_LABEL "SIMULATED"
#define RESULT_FRAME "build/simulated.rgb565"
#endif

static unsigned keys, frames, batches, polls, queries;
static bool rgb;
static const unsigned x = 1u << 8, select_key = 1u << 2, start_key = 1u << 3;

static void poll_input(void) { ++polls; }
static int16_t button(unsigned port, unsigned device, unsigned i, unsigned id)
{
    assert(!port && device == 1 && !i && (id == 2 || id == 3 || id == 8));
    ++queries;
    return (keys >> id) & 1;
}

static bool environment(unsigned cmd, void *arg)
{
    assert(cmd == 10 && *(enum retro_pixel_format *)arg == RETRO_PIXEL_FORMAT_RGB565);
    return rgb;
}

static void capture(const void *p, unsigned w, unsigned h, size_t pitch)
{
    assert(p && w == 640 && h == 480 && pitch == 1280);
    assert(((const uint16_t *)p)[0] == (rgb ? 0x10a2 : 0x0842));
    ++frames;
}

static size_t sound(const int16_t *p, size_t count)
{
    assert(p && count == 800 && p[0] == 0 && p[1599] == 0);
    ++batches;
    return count;
}

static void step(unsigned mask)
{
    unsigned prior = frames;
    unsigned prior_queries = queries;
    bool ready = probe.state == B10_READY;
    keys = mask;
    retro_run();
    assert(frames == prior+1 && batches == frames && polls == frames);
    if (ready) assert(queries > prior_queries);
    else assert(queries == prior_queries);
    assert(probe.parent == getpid() && !probe.pid && probe.code == -1 && !probe.error);
}

static void save(const char *file)
{
#ifdef B10_HOST_FRAMES
    FILE *f = fopen(file, "wb");
    assert(f && fwrite(frame, sizeof frame, 1, f) == 1 && !fclose(f));
#else
    (void)file;
#endif
}

/* The frontend decides whether Quit calls unload, deinit or neither.
 * Exercise only our side of that boundary, without simulating a Quit success. */
static void menu_sequence(unsigned first)
{
    unsigned second = first == select_key ? start_key : select_key;
    enum b10_state state = probe.state;
    unsigned runs = probe.runs;
    step(first); step(first | second); step(first | second); step(second);
    step(0);
    assert(probe.state == state && probe.runs == runs && !probe.pending);
}

static void teardown(unsigned cycle)
{
    unsigned prior = frames;
    if (cycle & 2) retro_unload_game();
    else retro_deinit();
    retro_run();
    retro_unload_game();
    retro_deinit();
    retro_run();
    assert(!loaded && !armed && !probe.pending && frames == prior && polls == prior);
}

int main(void)
{
    struct retro_game_info game = {.path="synthetic.nes"};
    unsigned menu = select_key | start_key;
    retro_set_environment(environment);
    retro_set_video_refresh(capture);
    retro_set_audio_sample_batch(sound);
    retro_set_input_poll(poll_input);
    retro_set_input_state(button);
    for (unsigned i = 0; i < 32; ++i) {
        rgb = !(i & 1);
        retro_init();
        assert(retro_load_game(&game));
        step(x); step(x); step(0); step(menu); step(x);
        step(0); step(x | select_key); step(0); step(x | start_key);
        assert(probe.state == B10_READY && !probe.runs && !probe.pending);
        if (!i) save("build/ready.rgb565");
        teardown(i);
        /* No X at all in this new session. */
        retro_init();
        assert(retro_load_game(&game));
        step(0);
        menu_sequence(select_key);
        menu_sequence(start_key);
        assert(probe.state == B10_READY && !probe.runs);
        teardown(i);

        retro_init();
        assert(retro_load_game(&game));
        step(0); step(x);
        assert(probe.state == B10_WAIT && probe.pending && probe.runs == 1);
        step(x);
        assert(!probe.pending && probe.state == EXPECTED_STATE && probe.runs == 1);
        assert(!strcmp(b10_label(probe.state), EXPECTED_LABEL));
        if (!i) save(RESULT_FRAME);
        retro_reset(); step(0); step(x); step(0); step(menu);
        assert(probe.state == EXPECTED_STATE && probe.runs == 1);
        menu_sequence(start_key);
        menu_sequence(select_key);
        teardown(i);

        retro_init();
        assert(retro_load_game(&game));
        step(0);
        assert(probe.state == B10_READY && !probe.runs);
        step(x); retro_unload_game(); retro_deinit();
        assert(!loaded && !probe.pending);
    }
    puts("[PASS] " EXPECTED_LABEL ", READY, menu keys, teardown and reopen x32");
    return 0;
}
