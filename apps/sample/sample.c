#include "sample.h"
#include "pf_text.h"
#include "pf_widgets.h"
#include <inttypes.h>
#include <stdio.h>

static void init(void *context)
{
    sample_state *state = context;
    *state = (sample_state){0};
}

static void handle(void *context, pf_action action)
{
    sample_state *state = context;
    switch (action) {
    case PF_ACCEPT:
        if (state->scores[state->selected] < UINT32_MAX) {
            ++state->scores[state->selected];
        }
        break;
    case PF_BACK:
        state->exiting = 1;
        break;
    case PF_PAGE_PREV:
        state->selected = 0;
        break;
    case PF_PAGE_NEXT:
        state->selected = SAMPLE_PLAYERS - 1;
        break;
    default:
        pf_list_move(&state->selected, SAMPLE_PLAYERS, action);
        break;
    }
}

static void draw(void *context, pf_surface *surface)
{
    static const char *const players[SAMPLE_PLAYERS] = {"PLAYER ONE", "PLAYER TWO", "PLAYER THREE"};
    const sample_state *state = context;
    const uint32_t accent = pf_mode_accent(PF_MODE_APPLICATIONS);
    pf_clear(surface, PF_COLOR_BG);
    pf_header(surface, "OFFLINE");
    pf_text_draw(surface, PF_MARGIN, PF_LIST_TITLE_Y, "SCOREBOARD", 3, PF_COLOR_TEXT);
    for (unsigned i = 0; i < SAMPLE_PLAYERS; ++i) {
        char score[11];
        int focused = i == state->selected;
        int y = pf_list_row(surface, i, focused);
        if (focused) {
            pf_rect(surface, PF_MARGIN, y + 4, 4, PF_LIST_ROW_H - 8, accent);
        }
        pf_text_draw(surface, PF_MARGIN + 12, y + 12, players[i], 2, PF_COLOR_TEXT);
        snprintf(score, sizeof score, "%" PRIu32, state->scores[i]);
        pf_text_draw_right(surface, PF_SCREEN_W - PF_MARGIN - 12, y + 12, score, 2, PF_COLOR_TEXT);
    }
    pf_text_draw(surface, PF_MARGIN, PF_LIST_HINT_Y,
                 "UP DOWN  SELECT PLAYER    LEFT RIGHT  FIRST / LAST", 1, PF_COLOR_MUTED);
    int enabled = state->scores[state->selected] < UINT32_MAX;
    pf_footer_actions(surface, "ADD POINT", enabled, accent, "EXIT", enabled ? NULL : "SCORE FULL");
}

static int exit_requested(void *context)
{
    const sample_state *state = context;
    return state->exiting;
}

const pf_app sample_app = {init, handle, draw, exit_requested};
