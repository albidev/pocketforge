#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <SDL.h>
#include "tools/apps_seed.h"
#include "../apps/graphics-demo/desktop_play.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <inttypes.h>
#include <time.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #test); \
        exit(1); \
    } \
} while (0)

enum input { NORMAL, DISCARD, QUIT, ESCAPE, FINAL_POLL, EXIT_BACK, EXIT_QUIT,
             CLOCK_START, CLOCK_POLL, PLAY_CLOSE, MAIN_CLOSE, APP_BROWSE, APP_CARD, BOTH_CARDS };
static Uint32 launcher_id;
static enum input input;
static const char success[] = "action=play status=OK result=EXITED\n";
static long elapsed_ms;
static unsigned samples;
static uint64_t start_sample;
static uint64_t second_sample;
static const long deadline_ms = 21600000;
static const char *save_line; /* Q30: expected action=play-saves line, or NULL */
/* Q31: Details hashes (entry, Play focused) when the registry blocks Play, or NULL. */
static const char *blocked_entry;
static const char *blocked_focus;
static char *save_root;
static const char *meta_file;

static unsigned payloads_released;
static unsigned payloads_queued;

void pf_test_free(void *payload)
{
    CHECK(payload);
    payloads_released++;
    SDL_free(payload);
}

static void push_payloads(void)
{
    const Uint32 types[] = {
        SDL_DROPFILE,
#if SDL_VERSION_ATLEAST(2, 0, 5)
        SDL_DROPTEXT,
#endif
#if SDL_VERSION_ATLEAST(2, 0, 22)
        SDL_TEXTEDITING_EXT,
#endif
    };
    for (size_t i = 0; i < sizeof types / sizeof *types; i++) {
        SDL_Event event = {0};
        event.type = types[i];
        char *payload = SDL_strdup("synthetic text");
        CHECK(payload);
#if SDL_VERSION_ATLEAST(2, 0, 22)
        if (event.type == SDL_TEXTEDITING_EXT) {
            event.editExt.text = payload;
        } else
#endif
        {
            event.drop.file = payload;
        }
        CHECK(SDL_PushEvent(&event) == 1);
        payloads_queued++;
    }
}

static void push(Uint32 type, SDL_Keycode key)
{
    SDL_Event event = {0};
    event.type = type;
    event.key.keysym.sym = key;
    CHECK(SDL_PushEvent(&event) == 1);
}

static void push_close(Uint32 id)
{
    SDL_Event event = {0};
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_CLOSE;
    event.window.windowID = id;
    CHECK(SDL_PushEvent(&event) == 1);
}

SDL_Renderer *pf_test_renderer(SDL_Window *window, int index, Uint32 flags)
{
    launcher_id = SDL_GetWindowID(window);
    CHECK(launcher_id != 0);
    if (input == MAIN_CLOSE) {
        push_close(launcher_id);
    }
    return SDL_CreateRenderer(window, index, flags);
}

/* Queue navigation at startup. End normal sessions after the launcher presents again. */
int pf_test_sdl_init(Uint32 flags)
{
    CHECK(flags & SDL_INIT_VIDEO);
    CHECK(SDL_Init(SDL_INIT_VIDEO) == 0);
#ifdef SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE
    CHECK(SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"));
#endif
    if (input == MAIN_CLOSE) {
        return 0;
    }
    if (input == APP_BROWSE || input == APP_CARD || input == BOTH_CARDS) {
        push(SDL_KEYDOWN, SDLK_RIGHT);
        push(SDL_KEYDOWN, SDLK_RETURN);
        if (input == APP_BROWSE) {
            push(SDL_KEYDOWN, SDLK_PAGEDOWN);
            push(SDL_KEYDOWN, SDLK_RETURN);
            push(SDL_KEYDOWN, SDLK_BACKSPACE);
        } else if (input == BOTH_CARDS) {
            push(SDL_KEYDOWN, SDLK_BACKSPACE);
            push(SDL_KEYDOWN, SDLK_LEFT);
            push(SDL_KEYDOWN, SDLK_RETURN);
        }
        return 0;
    }
    const SDL_Keycode keys[] = {SDLK_RETURN, SDLK_RETURN, SDLK_RETURN, SDLK_DOWN, SDLK_RETURN};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        push(SDL_KEYDOWN, keys[i]);
        if (i == 0) {
            push_payloads();
        }
    }
    return 0;
}

void pf_test_present(SDL_Renderer *renderer)
{
    CHECK(input != MAIN_CLOSE);
    SDL_RenderPresent(renderer);
    push(SDL_QUIT, 0);
    push_payloads();
}

pf_runtime_status pf_test_step(pf_runtime *runtime)
{
    pf_runtime_status status = pf_runtime_step(runtime);
    if (runtime->last_result == PF_RUNTIME_RESULT_EXITED) {
        if (input == EXIT_BACK) {
            push(SDL_KEYDOWN, SDLK_BACKSPACE);
        } else if (input == EXIT_QUIT) {
            push(SDL_QUIT, 0);
            push_payloads();
        }
    }
    return status;
}

void pf_test_play_finished(pf_launcher *state, pf_runtime_status status, pf_runtime_result result)
{
    CHECK(payloads_released == payloads_queued);
    pf_launcher_play_finished(state, status, result);
}

int pf_test_clock_gettime(clockid_t id, struct timespec *now)
{
    CHECK(id == CLOCK_MONOTONIC);
    if ((input == CLOCK_START && samples == 1) || (input == CLOCK_POLL && samples == 2)) {
        /* A failed syscall leaves the output unspecified. Supply deterministic poison. */
        *now = (struct timespec){0};
        return -1;
    }
    *now = (struct timespec){.tv_sec = 700};
    return 0;
}

static int cancels_play(enum input events)
{
    return events == QUIT || events == ESCAPE || events == PLAY_CLOSE;
}

static uint64_t trace_clock(void *context)
{
    samples++;
    if (samples == 1 && input == PLAY_CLOSE) {
        push_close(launcher_id);
    }
    if (samples == 1 && input == DISCARD) {
        push_close(launcher_id + 1);
    }
    unsigned inject_at = input == FINAL_POLL ? 2 : 1;
    if (samples == inject_at && (input == DISCARD || input == QUIT ||
                                 input == ESCAPE || input == FINAL_POLL)) {
        if (input == DISCARD) {
            SDL_Event event = {0};
            event.type = SDL_CONTROLLERBUTTONDOWN;
            event.cbutton.button = SDL_CONTROLLER_BUTTON_B;
            CHECK(SDL_PushEvent(&event) == 1);
            push_payloads();
        }
        push(SDL_KEYDOWN, SDLK_RETURN);
        if (input == QUIT) {
            push(SDL_QUIT, 0);
        } else if (input == ESCAPE) {
            push(SDL_KEYDOWN, SDLK_ESCAPE);
        }
        push(SDL_KEYDOWN, SDLK_BACKSPACE);
    }
    if (samples == 2 && cancels_play(input)) {
        push_payloads();
    }
    uint64_t now;
    if (elapsed_ms < 0) {
        now = pf_desktop_clock(context);
        if ((input == CLOCK_START && samples == 1) || (input == CLOCK_POLL && samples == 2)) {
            CHECK(now == UINT64_MAX);
        }
    } else {
        const uint64_t epoch = 700000;
        now = samples == 1 ? epoch : epoch + (uint64_t)elapsed_ms;
    }
    if (samples == 1) {
        start_sample = now;
    } else if (samples == 2) {
        second_sample = now;
    }
    return now;
}

static void trace_delay(void)
{
    CHECK(elapsed_ms < 0 || samples >= 2);
    pf_desktop_delay();
}

static void expect_line(FILE *trace, const char *expected)
{
    char line[256];
    CHECK(fgets(line, sizeof line, trace));
    if (strcmp(line, expected)) {
        fprintf(stderr, "expected %sreceived %s", expected, line);
        exit(1);
    }
}

static void expect_selection(FILE *trace, unsigned seq, const char *action, const char *screen,
                             unsigned selected, unsigned game, const char *hash)
{
    char line[128];
    int n = snprintf(line, sizeof line,
                     "seq=%u action=%s screen=%s selected=%u platform=0 game=%u hash=%s\n",
                     seq, action, screen, selected, game, hash);
    CHECK(n > 0 && (size_t)n < sizeof line);
    expect_line(trace, line);
}

static void expect_frame(FILE *trace, unsigned seq, const char *action, const char *screen,
                         unsigned game, const char *hash)
{
    expect_selection(trace, seq, action, screen, 0, game, hash);
}

static void check_trace(enum input events, const char *expected)
{
    static int has_history;
    FILE *trace = fopen(getenv("PF_DESKTOP_TRACE"), "r");
    CHECK(trace);
    expect_frame(trace, 0, "start", "home", 0, "3266a369");
    if (events != MAIN_CLOSE) {
        expect_frame(trace, 1, "accept", "platforms", 0, has_history ? "0481ab79" : "c76bcaa1");
        expect_frame(trace, 2, "accept", "games", 1, "bbb5c574");
        CHECK(!blocked_entry || !expected);
        expect_frame(trace, 3, "accept", "details", 1,
                     blocked_entry ? blocked_entry : expected ? "589f0b07" : "b5f45c78");
        expect_frame(trace, 4, "down", "details", 1,
                     blocked_focus ? blocked_focus : expected ? "86eba771" : "d72efcf7");
        const char *result_hash = blocked_focus ? blocked_focus : "d72efcf7";
        if (expected) {
            expect_line(trace, expected);
            if (save_line) {
                expect_line(trace, save_line);
            }
            if (!strcmp(expected, success)) {
                has_history = 1;
                result_hash = "4cb5c8da";
            } else {
                result_hash = "da699b7a";
            }
        }
        if (!cancels_play(events) && events != EXIT_QUIT) {
            expect_frame(trace, 5, "accept", "details", 1, result_hash);
        }
    }
    CHECK(fgetc(trace) == EOF && !ferror(trace));
    CHECK(fclose(trace) == 0);
}

static unsigned blocked_runs, total_runs;

static void run(char *map, long elapsed, enum input events, const char *expected, unsigned count)
{
    blocked_runs += blocked_entry != NULL;
    total_runs++;
    char *emu = realpath("emu", NULL);
    char *roms = realpath("roms", NULL);
    CHECK(emu && roms);
    char *args[16];
    int argc = 0;
    args[argc++] = "desktop";
    args[argc++] = "games.pfc";
    args[argc++] = "--gaming-root";
    args[argc++] = "store";
    args[argc++] = "--emulators";
    args[argc++] = map;
    args[argc++] = "--emulator-root";
    args[argc++] = emu;
    args[argc++] = "--rom-root";
    args[argc++] = roms;
    if (save_root) {
        args[argc++] = "--save-root";
        args[argc++] = save_root;
    }
    if (meta_file) {
        args[argc++] = "--emulator-meta";
        args[argc++] = (char *)meta_file;
    }
    args[argc] = NULL;
    input = events;
    samples = 0;
    payloads_released = 0;
    payloads_queued = 0;
    elapsed_ms = elapsed;
    CHECK(pf_desktop_run(argc, args, trace_clock, trace_delay) == 0);
    CHECK(payloads_released == payloads_queued);
    free(roms);
    free(emu);
    check_trace(events, expected);
    /* Q21 cancellation cleanup also samples this clock. */
    long expected_elapsed = cancels_play(events) ? deadline_ms : elapsed;
    if (expected_elapsed >= 0) {
        CHECK(samples >= 2 && second_sample - start_sample == (uint64_t)expected_elapsed);
        printf("Play clock advance at second sample: %" PRIu64 " ms\n",
               second_sample - start_sample);
    }
    static pf_gaming_state store;
    CHECK(pf_gs_load(&store, "store") == PF_GS_OK);
    if (store.history_count != 1 || store.history[0].play_count != count) {
        fprintf(stderr, "history expected=%u observed=%u entries=%zu", count,
                store.history_count ? store.history[0].play_count : 0u,
                (size_t)store.history_count);
        fputc(10, stderr);
        CHECK(store.history_count == 1 && store.history[0].play_count == count);
    }
    CHECK(!strcmp(store.history[0].game_id, "game:v1:main:0:- '\";$ test.zip"));
}

/* Q30 desktop vertical slice: Gaming -> Platform -> Games -> Details -> Play -> emulator
 * running with PF_SAVE_DIR -> exit -> Details, twice. The second launch must find the first
 * save and extend it; nothing is deleted or rewritten by PocketForge. */
static size_t read_slot(const char *path, char *out, size_t size)
{
    FILE *slot = fopen(path, "rb");
    if (!slot) {
        return 0;
    }
    size_t n = fread(out, 1, size - 1u, slot);
    out[n] = '\0';
    CHECK(fclose(slot) == 0);
    return n;
}

static unsigned test_save_slice(void)
{
    if (access("saving.pfem", F_OK) != 0) {
        return 0; /* driver run without the Q30 saver fixture */
    }
    save_root = realpath("saves", NULL);
    CHECK(save_root);
    char slot[4096];
    CHECK(snprintf(slot, sizeof slot,
                   "%s/main/arcade/-%%20%%27%%22%%3B%%24%%20test.zip%%save/slot.sav",
                   save_root) < (int)sizeof slot);
    char *rom = realpath("roms/- '\";$ test.zip", NULL);
    CHECK(rom);
    char expected_once[4096];
    CHECK(snprintf(expected_once, sizeof expected_once, "%s\n", rom) <
          (int)sizeof expected_once);
    char bytes[8192];
    CHECK(read_slot(slot, bytes, sizeof bytes) == 0);
    save_line = "action=play-saves game=EXITED emulator=arcade before=ABSENT after=PRESENT "
                "files=1 shrunk=0\n";
    run("saving.pfem", -1, NORMAL, success, 8);
    CHECK(read_slot(slot, bytes, sizeof bytes) == strlen(expected_once));
    CHECK(!strcmp(bytes, expected_once));
    save_line = "action=play-saves game=EXITED emulator=arcade before=PRESENT after=PRESENT "
                "files=1 shrunk=0\n";
    run("saving.pfem", -1, EXIT_BACK, success, 9);
    CHECK(read_slot(slot, bytes, sizeof bytes) == 2u * strlen(expected_once));
    CHECK(!strncmp(bytes, expected_once, strlen(expected_once)));
    /* A save root that is not a directory fails before launch; the save is untouched. */
    free(save_root);
    save_root = realpath("games.pfc", NULL);
    CHECK(save_root);
    save_line = "action=play-saves game=SAVE emulator=arcade before=ROOT_MISSING after=NONE "
                "files=0 shrunk=0\n";
    run("saving.pfem", -1, NORMAL, "action=play status=ARGUMENT result=NONE\n", 9);
    CHECK(read_slot(slot, bytes, sizeof bytes) == 2u * strlen(expected_once));
    save_line = NULL;
    free(save_root);
    save_root = NULL;
    free(rom);
    return 3;
}

int pf_test_desktop_main(int argc, char **argv);

/* Q30 rejected these before launch as ARGUMENT/NONE. Q31 rediscovers on Details, so Play is
 * disabled with the reason, A launches nothing and the play history is unchanged. */
static void test_discovery_rejections(void)
{
    struct stat info;
    CHECK(stat("emu/fake", &info) == 0);
    CHECK(chmod("emu/fake", 0644) == 0);
    blocked_entry = "82e2ce5f";
    blocked_focus = "b32c272d";
    run("valid.pfem", -1, NORMAL, NULL, 1);
    CHECK(chmod("emu/fake", 0755) == 0);
    CHECK(rename("emu/fake", "emu/fake-missing") == 0);
    blocked_entry = "9aeaafbc";
    blocked_focus = "5efcec0f";
    run("valid.pfem", -1, NORMAL, NULL, 1);
    blocked_entry = NULL;
    blocked_focus = NULL;
    CHECK(rename("emu/fake-missing", "emu/fake") == 0);
}

static void run_apps_trace(int argc, char **argv, const char *screen, const char *hash)
{
    CHECK(pf_test_desktop_main(argc, argv) == 0);
    FILE *trace = fopen(getenv("PF_DESKTOP_TRACE"), "r");
    CHECK(trace);
    expect_frame(trace, 0, "start", "home", 0, "3266a369");
    expect_selection(trace, 1, "right", "home", 1, 0, "ee0e7977");
    expect_selection(trace, 2, "accept", screen, 1, 0, hash);
    if (input == APP_BROWSE) {
        expect_selection(trace, 3, "page-next", "apps", 1, 0, "f5fbe728");
        expect_selection(trace, 4, "accept", "app-details", 1, 0, "ad195197");
        expect_selection(trace, 5, "back", "apps", 1, 0, "f5fbe728");
    } else if (input == BOTH_CARDS) {
        expect_selection(trace, 3, "back", "home", 1, 0, "ee0e7977");
        expect_frame(trace, 4, "left", "home", 0, "3266a369");
        expect_frame(trace, 5, "accept", "platforms", 0, "1a6aca38");
    }
    CHECK(fgetc(trace) == EOF && !ferror(trace));
    CHECK(fclose(trace) == 0);
}

/* -Wswitch requires a destination for every pf_apps_status, including future additions. */
static const char *apps_screen(pf_apps_status status)
{
    switch (status) {
    case PF_APPS_OFF:
        return "mode";
    case PF_APPS_READY:
        return "apps";
    case PF_APPS_UNAVAILABLE:
    case PF_APPS_INVALID:
    case PF_APPS_VERSION:
        return "apps-error";
    }
    abort();
}

static void write_index(const char *path, const unsigned char *bytes, size_t size)
{
    FILE *fixture = fopen(path, "wb");
    CHECK(fixture);
    CHECK(fwrite(bytes, 1, size, fixture) == size);
    CHECK(fclose(fixture) == 0);
}

static void test_apps_trace(void)
{
    static unsigned char bytes[8 + 21 * PF_REGISTRY_RECORD_SIZE];
    size_t size = apps_seed(bytes, 21, 0);
    write_index("apps.pfa", bytes, size);
    write_index("truncated.pfa", bytes, 4);
    bytes[3] = 2;
    write_index("future.pfa", bytes, 4);

    static const struct {
        char *index_path;
        const char *hash;
    } cases[] = {
        [PF_APPS_OFF] = {NULL, "f988f4af"},
        [PF_APPS_READY] = {"apps.pfa", "f254ce4c"},
        [PF_APPS_UNAVAILABLE] = {"missing.pfa", "d1ebdaa4"},
        [PF_APPS_INVALID] = {"truncated.pfa", "6e856e17"},
        [PF_APPS_VERSION] = {"future.pfa", "a81ffe07"}
    };
    const size_t count = sizeof cases / sizeof *cases;
    _Static_assert(sizeof cases / sizeof *cases == PF_APPS_VERSION + 1, "missing loader state");
    unsigned runs = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *screen = apps_screen((pf_apps_status)i);
        CHECK(cases[i].hash);
        char *path = cases[i].index_path;
        CHECK((path == NULL) == (i == PF_APPS_OFF));
        char *args[] = {"desktop", path ? "--apps-index" : NULL, path, NULL};
        input = i == PF_APPS_READY ? APP_BROWSE : APP_CARD;
        run_apps_trace(path ? 3 : 1, args, screen, cases[i].hash);
        ++runs;

        /* OFF omits the index. Use the default ROM root ID to exercise both argv orders. */
        char *flag = path ? "--apps-index" : "--rom-root-id";
        char *value = path ? path : "main";
        char *orders[][5] = {
            {"desktop", "games.pfc", flag, value, NULL},
            {"desktop", flag, value, "games.pfc", NULL}
        };
        input = BOTH_CARDS;
        for (size_t j = 0; j < sizeof orders / sizeof *orders; ++j) {
            run_apps_trace(4, orders[j], screen, cases[i].hash);
            ++runs;
        }
    }
    printf("desktop-apps-trace: %u SDL dummy runs (%zu states alone and in both catalog orders)\n",
           runs, count);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 && chdir(argv[1]) == 0);
    test_apps_trace();
    const char *failed = "action=play status=OK result=FAILED\n";
    const char *timeout = "action=play status=TIMEOUT result=TIMEOUT\n";
    const char *cancel = "action=play status=CANCELLED result=CANCELLED\n";
    run("valid.pfem", -1, NORMAL, success, 1);
    test_discovery_rejections();
    run("failing.pfem", -1, NORMAL, failed, 1);
    run("invalid.pfem", -1, NORMAL, NULL, 1);
    alarm(3);
    run("fifo.pfem", -1, NORMAL, NULL, 1);
    alarm(0);
    run("directory.pfem", -1, NORMAL, NULL, 1);
    run("valid.pfem", -1, MAIN_CLOSE, NULL, 1);
    run("waiting.pfem", deadline_ms, PLAY_CLOSE, cancel, 1);
    run("waiting.pfem", deadline_ms, QUIT, cancel, 1);
    run("waiting.pfem", deadline_ms, ESCAPE, cancel, 1);
    run("valid.pfem", -1, DISCARD, success, 2);
    run("valid.pfem", deadline_ms - 1, NORMAL, success, 3);
    run("valid.pfem", deadline_ms, FINAL_POLL, timeout, 3);
    run("valid.pfem", deadline_ms + 1, NORMAL, timeout, 3);
    run("valid.pfem", -1, EXIT_BACK, success, 4);
    run("valid.pfem", -1, EXIT_QUIT, success, 5);
    run("valid.pfem", -1, CLOCK_START, timeout, 5);
    run("valid.pfem", -1, CLOCK_POLL, timeout, 5);
    run("valid.pfem", -1, NORMAL, success, 6);
    meta_file = "valid.pfer";
    run("valid.pfem", -1, NORMAL, success, 7);
    meta_file = "stock.pfer";
    blocked_entry = "0ab7e964";
    blocked_focus = "1b28d61f";
    run("valid.pfem", -1, NORMAL, NULL, 7);
    blocked_entry = NULL;
    blocked_focus = NULL;
    meta_file = "invalid.pfer";
    run("valid.pfem", -1, NORMAL, NULL, 7);
    meta_file = "missing.pfer";
    run("valid.pfem", -1, NORMAL, NULL, 7);
    meta_file = NULL;
    unsigned save_runs = test_save_slice();
    /* Q31: an absent executable or core is reported on Details; A launches nothing and the
     * play history is unchanged. The frames differ from the Q24 enabled and no-map ones. */
    unsigned plays = save_runs ? 9u : 7u;
    blocked_entry = "9aeaafbc";
    blocked_focus = "5efcec0f";
    run("absent-exe.pfem", -1, NORMAL, NULL, plays);
    blocked_entry = "540155a4";
    blocked_focus = "9c80e4cf";
    run("absent-core.pfem", -1, NORMAL, NULL, plays);
    blocked_entry = NULL;
    blocked_focus = NULL;
    CHECK(total_runs == 26u + save_runs);
    printf("desktop-play-trace: %u SDL dummy runs, %u successes, 3 cancels, 4 timeouts, "
           "1 failed exit, 3 rejected maps, 1 main close, %u save-root runs, %u blocked\n",
           26u + save_runs,
           7u + (save_runs ? save_runs - 1u : 0u), save_runs, blocked_runs);
    return 0;
}
