#include "pf_graphics.h"
#include "pf_theme.h"
#include <SDL.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

/* Exercise the real video backend with synthetic keyboard input and a dummy window. */
static int scale;
static unsigned event_index;
static uint32_t logical[PF_SCREEN_H * PF_SCREEN_W];
static uint32_t readback[2 * PF_SCREEN_H][2 * PF_SCREEN_W];

SDL_Window *sample_test_window(const char *title, int x, int y, int w, int h, Uint32 flags)
{
    scale = getenv("PF_SAMPLE_TEST_DOUBLE") ? 2 : 1;
    return SDL_CreateWindow(title, x, y, w * scale, h * scale, flags);
}

int sample_test_wait(SDL_Event *event)
{
    static const SDL_Keycode keys[] = {
        SDLK_UP, SDLK_RETURN, SDLK_DOWN, SDLK_z, SDLK_DOWN, SDLK_DOWN, SDLK_z, SDLK_UP,
        SDLK_RETURN, SDLK_LEFT, SDLK_RIGHT, SDLK_RETURN, SDLK_PAGEUP, SDLK_y, SDLK_PAGEDOWN,
        SDLK_x
    };
    if (event_index == sizeof keys / sizeof keys[0]) {
        fputs("sample_test_wait: read past exit\n", stderr);
        exit(1);
    }
    *event = (SDL_Event){0};
    event->type = SDL_KEYDOWN;
    event->key.keysym.sym = keys[event_index++];
    return 1;
}

void sample_test_present(SDL_Renderer *renderer)
{
    int w;
    int h;
    if (SDL_GetRendererOutputSize(renderer, &w, &h) ||
        w != scale * PF_SCREEN_W || h != scale * PF_SCREEN_H ||
        SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGB888, readback,
                             sizeof readback[0])) {
        fputs("sample_test_present: readback failed\n", stderr);
        exit(1);
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint32_t pixel = readback[y][x] & 0x00ffffffu;
            uint32_t *target = &logical[(y / scale) * PF_SCREEN_W + x / scale];
            if (x % scale == 0 && y % scale == 0) {
                *target = pixel;
            } else if (*target != pixel) {
                fputs("sample_test_present: scaled pixel mismatch\n", stderr);
                exit(1);
            }
        }
    }
    pf_surface surface = {logical, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    printf("%08" PRIx32 "\n", pf_surface_hash(&surface));
    SDL_RenderPresent(renderer);
}
