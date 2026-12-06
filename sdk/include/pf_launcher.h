#ifndef PF_LAUNCHER_H
#define PF_LAUNCHER_H
#include "pf_graphics.h"
#include "pf_catalog.h"
#include "pf_input.h"
#include "pf_theme.h"
/* Visible screen derived from the state; stable values. */
typedef enum {
    PF_SCREEN_HOME,
    PF_SCREEN_MODE,
    PF_SCREEN_PLATFORMS,
    PF_SCREEN_GAMES,
    PF_SCREEN_SEARCH
} pf_screen;
/* Rows per page in the platform and game lists; LEFT/RIGHT move by one page. */
#define PF_LAUNCHER_PAGE_ROWS PF_LIST_PAGE_ROWS
#define PF_LAUNCHER_QUERY_MAX 32u
/* selected: home card (0 Gaming, 1 Applications, 2 Developer, 3 Connected).
 * opened: 0 home, 1 mode or platform list, 2 game list, 3 virtual-keyboard search.
 * Zero-initialize, then set catalog to a validated pf_catalog (or NULL).
 * matches is caller-owned storage for catalog record indices; set capacity in
 * entries. A missing/undersized buffer leaves Games unfiltered and disables search.
 * Out-of-range fields are normalized before use; selected > 3 is ignored. */
typedef struct {
    unsigned selected;
    int opened;
    pf_catalog *catalog;
    uint32_t game_index;
    unsigned platform;
    uint32_t first[PF_CATALOG_SYSTEM_COUNT];
    uint32_t counts[PF_CATALOG_SYSTEM_COUNT];
    int indexed;
    uint32_t *matches;
    uint32_t match_capacity;
    char query[PF_LAUNCHER_QUERY_MAX+1u];
    uint32_t query_length;
    uint32_t match_count;
    uint32_t search_index;
    unsigned remembered_col;
    int hide_other_languages;
} pf_launcher;
void pf_launcher_input(pf_launcher *state, pf_action action);
void pf_launcher_draw(pf_surface *surface, const pf_launcher *state);
pf_screen pf_launcher_screen(const pf_launcher *state);
/* Lowercase stable names for traces and tests ("home", "games", "accept", ...). */
const char *pf_launcher_screen_name(pf_screen screen);
/* Same as pf_action_name(); kept for existing callers. */
const char *pf_launcher_action_name(pf_action action);
#endif
