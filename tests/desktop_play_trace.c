#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <SDL.h>
#include "pf_gaming_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #test); \
        exit(1); \
    } \
} while (0)

int pf_test_desktop_main(int argc, char **argv);

/* Exercise the normal SDL queue and keyboard mapping with a video-only test session. */
int pf_test_sdl_init(Uint32 flags)
{
    CHECK(flags & SDL_INIT_VIDEO);
    CHECK(SDL_Init(SDL_INIT_VIDEO) == 0);
    const SDL_Keycode keys[] = {SDLK_RETURN, SDLK_RETURN, SDLK_RETURN, SDLK_DOWN, SDLK_RETURN};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        SDL_Event event = {0};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = keys[i];
        CHECK(SDL_PushEvent(&event) == 1);
    }
    SDL_Event quit = {0};
    quit.type = SDL_QUIT;
    CHECK(SDL_PushEvent(&quit) == 1);
    return 0;
}

/* Advance only the desktop clock on its first post-start polling delay. */
static long elapsed_ms;
static int polling;

int pf_test_play_clock(clockid_t clock, struct timespec *now)
{
    if (elapsed_ms < 0) {
        return clock_gettime(clock, now);
    }
    long ms = polling ? elapsed_ms : 0;
    now->tv_sec = ms / 1000;
    now->tv_nsec = (ms % 1000) * 1000000;
    return 0;
}

int pf_test_play_delay(const struct timespec *delay, struct timespec *remaining)
{
    polling = 1;
    return nanosleep(delay, remaining);
}

static void run(char *map, long elapsed, const char *expected, unsigned count)
{
    char *emu = realpath("emu", NULL);
    char *roms = realpath("roms", NULL);
    CHECK(emu && roms);
    char *args[] = {"desktop", "games.pfc", "--gaming-root", "store", "--emulators", map,
                    "--emulator-root", emu, "--rom-root", roms, NULL};
    polling = 0;
    elapsed_ms = elapsed;
    CHECK(pf_test_desktop_main(10, args) == 0);
    free(roms);
    free(emu);
    FILE *trace = fopen(getenv("PF_DESKTOP_TRACE"), "r");
    CHECK(trace);
    char line[256];
    int plays = 0;
    int details = 0;
    while (fgets(line, sizeof line, trace)) {
        if (strstr(line, "action=play")) {
            CHECK(expected && !strcmp(line, expected));
            plays++;
        }
        if (strstr(line, "screen=details")) {
            details++;
        }
    }
    CHECK(plays == !!expected && details == 3);
    CHECK(fclose(trace) == 0);
    static pf_gaming_state store;
    CHECK(pf_gs_load(&store, "store") == PF_GS_OK);
    CHECK(store.history_count == 1 && store.history[0].play_count == count);
    CHECK(!strcmp(store.history[0].game_id, "game:v1:main:0:- '\";$ test.zip"));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 && chdir(argv[1]) == 0);
    const char *ok = "action=play status=OK result=EXITED\n";
    const char *timeout = "action=play status=TIMEOUT result=TIMEOUT\n";
    run("valid.pfem", -1, ok, 1);
    run("invalid.pfem", -1, NULL, 1);
    run("valid.pfem", 21599999, ok, 2);
    run("valid.pfem", 21600000, timeout, 2);
    run("valid.pfem", 21600001, timeout, 2);
    puts("desktop-play-trace: 5 SDL dummy runs, 2 successes, 2 timeouts, 1 invalid map");
    return 0;
}
