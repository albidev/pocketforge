#include "pf_graphics.h"
#include "pf_app.h"
#include "pf_theme.h"
#include <SDL.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

/* Exercise the real video backend with synthetic keyboard input and a dummy window. */
static int scale;
static unsigned event_index;
static uint32_t logical[PF_SCREEN_H * PF_SCREEN_W];
static uint32_t readback[2 * PF_SCREEN_H][2 * PF_SCREEN_W];

static SDL_Window *window;
static const char *ending;
static unsigned paints;
static unsigned expected_paints;
static int resized;
static pf_action expected_action;
static pf_app_input expected_input;
static const pf_app_backend *video_backend;

static pf_app_input checked_next(void *context, pf_action *action)
{
    pf_app_input input = video_backend->next_action(context, action);
    CHECK(input == expected_input);
    if (input == PF_APP_INPUT_ACTION) {
        CHECK(*action == expected_action);
    }
    return input;
}

static const struct {
    SDL_Keycode key;
    pf_action action;
} bindings[] = {
    {SDLK_UP, PF_UP}, {SDLK_DOWN, PF_DOWN}, {SDLK_LEFT, PF_LEFT}, {SDLK_RIGHT, PF_RIGHT},
    {SDLK_RETURN, PF_ACCEPT}, {SDLK_z, PF_ACCEPT}, {SDLK_y, PF_SEARCH}, {SDLK_PAGEUP, PF_PAGE_PREV},
    {SDLK_q, PF_PAGE_PREV}, {SDLK_PAGEDOWN, PF_PAGE_NEXT}, {SDLK_w, PF_PAGE_NEXT}
};
enum { KEY_COUNT = sizeof bindings / sizeof bindings[0] };

pf_app_run_result sample_test_run(pf_app_runner *runner, const pf_app_backend *backend, void *ctx)
{
    if (!ending) {
        return pf_app_run(runner, backend, ctx);
    }
    video_backend = backend;
    expected_paints = 1;
    const pf_app_backend checked = {checked_next, backend->present};
    pf_app_run_result result = pf_app_run(runner, &checked, ctx);
    CHECK(event_index == KEY_COUNT + 4);
    CHECK(paints == expected_paints);
    pf_app_run_result expected = PF_APP_RUN_EXITED;
    if (expected_input == PF_APP_INPUT_END) {
        expected = PF_APP_RUN_INPUT_END;
    } else if (expected_input == PF_APP_INPUT_ERROR) {
        expected = PF_APP_RUN_INPUT_ERROR;
    }
    CHECK(result == expected);
    return result;
}

SDL_Window *sample_test_window(const char *title, int x, int y, int w, int h, Uint32 flags)
{
    scale = getenv("PF_SAMPLE_TEST_DOUBLE") ? 2 : 1;
    ending = getenv("PF_SAMPLE_TEST_END");
    window = SDL_CreateWindow(title, x, y, w * scale, h * scale, flags);
    return window;
}

static int next_event(SDL_Event *event)
{
    CHECK(paints == expected_paints);
    CHECK(event_index < KEY_COUNT + 4);
    unsigned i = event_index++;
    *event = (SDL_Event){0};
    event->type = SDL_KEYDOWN;
    expected_input = PF_APP_INPUT_ACTION;
    if (i < KEY_COUNT) {
        event->key.keysym.sym = bindings[i].key;
        expected_action = bindings[i].action;
        ++expected_paints;
    } else if (i == KEY_COUNT) {
        event->key.keysym.sym = SDLK_RETURN;
        event->key.repeat = 1;
        expected_input = PF_APP_INPUT_ERROR; /* A repeat must stay inside next_action. */
    } else if (i == KEY_COUNT + 1) {
        SDL_SetWindowSize(window, 800, PF_SCREEN_H);
        SDL_PumpEvents();
        resized = 1;
        event->type = SDL_WINDOWEVENT;
        event->window.event = SDL_WINDOWEVENT_SIZE_CHANGED;
        event->window.windowID = SDL_GetWindowID(window);
        ++expected_paints;
    } else if (i == KEY_COUNT + 2) {
        CHECK(SDL_RenderClear(SDL_GetRenderer(window)) == 0);
        event->type = SDL_WINDOWEVENT;
        event->window.event = SDL_WINDOWEVENT_EXPOSED;
        event->window.windowID = SDL_GetWindowID(window);
        ++expected_paints;
    } else if (strcmp(ending, "wait-error") == 0) {
        expected_input = PF_APP_INPUT_ERROR;
        SDL_SetError("scripted wait failure");
        return 0;
    } else if (strcmp(ending, "quit") == 0) {
        event->type = SDL_QUIT;
        expected_input = PF_APP_INPUT_END;
    } else if (strcmp(ending, "close") == 0) {
        event->type = SDL_WINDOWEVENT;
        event->window.event = SDL_WINDOWEVENT_CLOSE;
        event->window.windowID = SDL_GetWindowID(window);
        expected_input = PF_APP_INPUT_END;
    } else {
        expected_action = PF_BACK;
        if (strcmp(ending, "escape") == 0) {
            event->key.keysym.sym = SDLK_ESCAPE;
        } else if (strcmp(ending, "backspace") == 0) {
            event->key.keysym.sym = SDLK_BACKSPACE;
        } else {
            CHECK(strcmp(ending, "x") == 0);
            event->key.keysym.sym = SDLK_x;
        }
    }
    return 1;
}

int sample_test_wait(SDL_Event *event)
{
    static const SDL_Keycode keys[] = {
        SDLK_UP, SDLK_RETURN, SDLK_DOWN, SDLK_z, SDLK_DOWN, SDLK_DOWN, SDLK_z, SDLK_UP,
        SDLK_RETURN, SDLK_LEFT, SDLK_RIGHT, SDLK_RETURN, SDLK_PAGEUP, SDLK_y, SDLK_PAGEDOWN,
        SDLK_x
    };
    if (ending) {
        return next_event(event);
    }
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
    ++paints;
    if (resized) {
        CHECK(SDL_GetRendererOutputSize(renderer, &w, &h) == 0);
        CHECK(w == 800 && h == PF_SCREEN_H);
        SDL_Rect viewport;
        SDL_RenderGetViewport(renderer, &viewport);
        SDL_Rect output = {0, 0, w, h};
        CHECK(SDL_RenderSetViewport(renderer, &output) == 0);
        memset(readback, 0xff, sizeof readback);
        CHECK(SDL_RenderReadPixels(renderer, &output, SDL_PIXELFORMAT_RGB888,
                                   readback, sizeof readback[0]) == 0);
        CHECK(SDL_RenderSetViewport(renderer, &viewport) == 0);
        int margin = (w - PF_SCREEN_W) / 2;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int col = x - margin;
                uint32_t expected = 0;
                if (col >= 0 && col < PF_SCREEN_W) {
                    expected = logical[y * PF_SCREEN_W + col];
                }
                CHECK((readback[y][x] & 0x00ffffffu) == expected);
            }
        }
        SDL_RenderPresent(renderer);
        return;
    }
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
    if (!ending) {
        printf("%08" PRIx32 "\n", pf_surface_hash(&surface));
    }
    SDL_RenderPresent(renderer);
}
