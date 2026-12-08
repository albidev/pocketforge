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

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
} video;

static int repaint(video *v)
{
    if (SDL_RenderClear(v->renderer) || SDL_RenderCopy(v->renderer, v->texture, NULL, NULL)) {
        return 1;
    }
    SDL_RenderPresent(v->renderer);
    return 0;
}

static int present(void *context, const pf_surface *surface)
{
    video *v = context;
    if (SDL_UpdateTexture(v->texture, NULL, surface->pixels,
                          surface->stride * (int)sizeof *surface->pixels)) {
        return 1;
    }
    return repaint(v);
}

static pf_app_input next_action(void *context, pf_action *action)
{
    video *v = context;
    SDL_Event event;
    while (SDL_WaitEvent(&event)) {
        if (event.type == SDL_QUIT) {
            return PF_APP_INPUT_END;
        }
        if (event.type == SDL_WINDOWEVENT && event.window.windowID == SDL_GetWindowID(v->window)) {
            if (event.window.event == SDL_WINDOWEVENT_CLOSE) {
                return PF_APP_INPUT_END;
            }
            if (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
                event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                if (repaint(v)) {
                    return PF_APP_INPUT_ERROR;
                }
            }
        }
        if (event.type == SDL_KEYDOWN && !event.key.repeat &&
            key_action(event.key.keysym.sym, action)) {
            return PF_APP_INPUT_ACTION;
        }
    }
    return PF_APP_INPUT_ERROR;
}

static int run(SDL_Window *window, SDL_Renderer *renderer, SDL_Texture *texture)
{
    static uint32_t pixels[PF_SCREEN_W * PF_SCREEN_H];
    pf_surface surface = {pixels, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    sample_state state;
    pf_app_runner runner = {&sample_app, &state, &surface, PF_APP_NEW};
    const pf_app_backend backend = {next_action, present};
    video v = {window, renderer, texture};
    pf_app_run_result result = pf_app_run(&runner, &backend, &v);
    return result == PF_APP_RUN_EXITED || result == PF_APP_RUN_INPUT_END ? 0 : 1;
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
