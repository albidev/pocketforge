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

static void run(char *map, int valid)
{
    char *emu = realpath("emu", NULL);
    char *roms = realpath("roms", NULL);
    CHECK(emu && roms);
    char *args[] = {"desktop", "games.pfc", "--gaming-root", "store", "--emulators", map,
                    "--emulator-root", emu, "--rom-root", roms, NULL};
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
            CHECK(!strcmp(line, "action=play status=OK result=EXITED\n"));
            plays++;
        }
        if (strstr(line, "screen=details")) {
            details++;
        }
    }
    CHECK(plays == valid && details == 3);
    CHECK(fclose(trace) == 0);
    static pf_gaming_state store;
    CHECK(pf_gs_load(&store, "store") == PF_GS_OK);
    CHECK(store.history_count == 1 && store.history[0].play_count == 1);
    CHECK(!strcmp(store.history[0].game_id, "game:v1:main:0:- '\";$ test.zip"));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 && chdir(argv[1]) == 0);
    run("valid.pfem", 1);
    run("invalid.pfem", 0);
    puts("desktop-play-trace: 2 SDL dummy runs, 1 clean exit, 1 persisted play");
    return 0;
}
