#include "sample.h"
#include "pf_theme.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

enum { SCRIPT_MAX = 32 };

static size_t parse(const char *script, pf_action actions[SCRIPT_MAX])
{
    static const char tokens[] = {
        [PF_UP] = 'U', [PF_DOWN] = 'D', [PF_LEFT] = 'L', [PF_RIGHT] = 'R',
        [PF_ACCEPT] = 'A', [PF_BACK] = 'B', [PF_SEARCH] = 'Y',
        [PF_PAGE_PREV] = '<', [PF_PAGE_NEXT] = '>', [PF_ACTION_COUNT] = '\0'
    };
    size_t i = 0;
    while (script[i]) {
        if (i == SCRIPT_MAX) {
            return 0;
        }
        const char *token = strchr(tokens, script[i]);
        if (!token) {
            return 0;
        }
        actions[i++] = (pf_action)(token - tokens);
    }
    return i;
}

int main(int argc, char **argv)
{
    pf_action actions[SCRIPT_MAX];
    size_t count = argc == 2 ? parse(argv[1], actions) : 0;
    if (!count) {
        fputs("Expected one script of 1 to 32 actions from UDLRABY<>.\n", stderr);
        return 2;
    }
    static uint32_t pixels[PF_SCREEN_W * PF_SCREEN_H];
    pf_surface surface = {pixels, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    sample_state state;
    pf_app_runner runner = {&sample_app, &state, &surface, PF_APP_NEW};
    for (size_t frame = 0; frame <= count; ++frame) {
        const pf_action *action = frame == 0 ? NULL : &actions[frame - 1];
        pf_app_result result = pf_app_frame(&runner, action);
        if (result == PF_APP_EXITED) {
            break;
        }
        if (result != PF_APP_DRAWN || printf("%08" PRIx32 "\n", pf_surface_hash(&surface)) < 0) {
            return 1;
        }
    }
    return fflush(stdout) == 0 ? 0 : 1;
}
