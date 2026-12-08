#include "sample.h"
#include "pf_theme.h"
#include <SDL.h>
#include <stdio.h>

static int key_action(SDL_Keycode key, pf_action *action)
{
    static const struct {
        SDL_Keycode key;
        pf_action action;
    } bindings[] = {
        {SDLK_UP, PF_UP}, {SDLK_DOWN, PF_DOWN}, {SDLK_LEFT, PF_LEFT}, {SDLK_RIGHT, PF_RIGHT},
        {SDLK_RETURN, PF_ACCEPT}, {SDLK_z, PF_ACCEPT}, {SDLK_BACKSPACE, PF_BACK},
        {SDLK_x, PF_BACK}, {SDLK_ESCAPE, PF_BACK}, {SDLK_y, PF_SEARCH},
        {SDLK_PAGEUP, PF_PAGE_PREV}, {SDLK_q, PF_PAGE_PREV},
        {SDLK_PAGEDOWN, PF_PAGE_NEXT}, {SDLK_w, PF_PAGE_NEXT}
    };
    for (size_t i = 0; i < sizeof bindings / sizeof bindings[0]; ++i) {
        if (key == bindings[i].key) {
            *action = bindings[i].action;
            return 1;
        }
    }
    return 0;
}

static int run(SDL_Window *window, SDL_Renderer *renderer, SDL_Texture *texture)
{
    static uint32_t pixels[PF_SCREEN_W * PF_SCREEN_H];
    pf_surface surface = {pixels, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    sample_state state;
    pf_app_runner runner = {&sample_app, &state, &surface, PF_APP_NEW};
    pf_app_result frame = pf_app_frame(&runner, NULL);
    while (frame == PF_APP_DRAWN) {
        if (SDL_UpdateTexture(texture, NULL, pixels, PF_SCREEN_W * sizeof *pixels) ||
            SDL_RenderClear(renderer) || SDL_RenderCopy(renderer, texture, NULL, NULL)) {
            return 1;
        }
        SDL_RenderPresent(renderer);
        SDL_Event event;
        for (;;) {
            if (!SDL_WaitEvent(&event)) {
                return 1;
            }
            if (event.type == SDL_QUIT) {
                return 0;
            }
            if (event.type == SDL_WINDOWEVENT && event.window.windowID == SDL_GetWindowID(window)) {
                if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                    return 0;
                }
                if (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
                    event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    break;
                }
            }
            pf_action action;
            if (event.type == SDL_KEYDOWN && !event.key.repeat &&
                key_action(event.key.keysym.sym, &action)) {
                frame = pf_app_frame(&runner, &action);
                break;
            }
        }
    }
    return frame == PF_APP_EXITED ? 0 : 1;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *texture = NULL;
    int rc = 1;
    if (SDL_Init(SDL_INIT_VIDEO) == 0) {
        SDL_EventState(SDL_DROPFILE, SDL_IGNORE);
#if SDL_VERSION_ATLEAST(2, 0, 5)
        SDL_EventState(SDL_DROPTEXT, SDL_IGNORE);
#endif
#if SDL_VERSION_ATLEAST(2, 0, 22)
        SDL_EventState(SDL_TEXTEDITING_EXT, SDL_IGNORE);
#endif
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
        window = SDL_CreateWindow("PocketForge | Scoreboard", SDL_WINDOWPOS_CENTERED,
                                  SDL_WINDOWPOS_CENTERED, PF_SCREEN_W, PF_SCREEN_H,
                                  SDL_WINDOW_RESIZABLE);
    }
    if (window) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (renderer && SDL_RenderSetLogicalSize(renderer, PF_SCREEN_W, PF_SCREEN_H) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STATIC,
                                    PF_SCREEN_W, PF_SCREEN_H);
    }
    if (texture) {
        rc = run(window, renderer, texture);
    }
    if (rc) {
        fprintf(stderr, "Sample desktop: %s\n", SDL_GetError());
    }
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
