#ifndef PF_LAUNCHER_H
#define PF_LAUNCHER_H
#include "pf_graphics.h"
#include "pf_catalog.h"
#include "pf_input.h"
#include "pf_emulator.h"
#include "pf_gaming_registry.h"
#include "pf_runtime.h"
#include "pf_registry.h"
#include "pf_theme.h"
#include "pf_gaming_state.h"
#include "pf_connected.h"
/* Visible screen derived from the state; stable values. */
typedef enum {
    PF_SCREEN_HOME,
    PF_SCREEN_MODE,
    PF_SCREEN_PLATFORMS,
    PF_SCREEN_GAMES,
    PF_SCREEN_SEARCH,
    PF_SCREEN_GLOBAL_RESULTS,
    PF_SCREEN_DETAILS,
    PF_SCREEN_FAVORITES,
    PF_SCREEN_RECENT,
    PF_SCREEN_APPS,
    PF_SCREEN_APP_DETAILS,
    PF_SCREEN_APPS_ERROR
} pf_screen;
typedef enum {
    PF_APPS_OFF, PF_APPS_READY, PF_APPS_UNAVAILABLE, PF_APPS_INVALID, PF_APPS_VERSION
} pf_apps_status;
/* Rows per page in the platform and game lists; LEFT/RIGHT move by one page. */
#define PF_LAUNCHER_PAGE_ROWS PF_LIST_PAGE_ROWS
#define PF_LAUNCHER_QUERY_MAX 32u
/* Caller-owned scratch for one launcher's saved lists. Allocate statically or on the heap.
 * Zero-initialize before attaching it. The launcher owns the contents while attached. */
typedef struct {
    uint32_t records[PF_GS_MAX_FAVORITES];
    uint32_t count;
    int valid;
} pf_launcher_saved_list;
/* selected: home card (0 Gaming, 1 Applications, 2 Developer, 3 Connected).
 * opened: 0 home, 1 mode/platforms, 2 games, 3 platform search, 4 global results,
 * 5 global search, 6 game details, 7 favorites, 8 recent, 10 app details. Zero-initialize.
 * matches is caller-owned storage for catalog record indices; set capacity in
 * entries. Missing/undersized storage disables search and leaves lists usable.
 * Out-of-range fields are normalized before use; selected > 3 is ignored. */
typedef struct {
    unsigned selected;
    int opened;
    pf_catalog *catalog;
    uint32_t game_index; /* Games list index; zero is its tools row. */
    uint32_t global_index; /* Global-results index; zero is its tools row. */
    unsigned platform;
    unsigned platform_index; /* Platforms row index; zero is its tools row. */
    int platform_tool_focused; /* platform_index names a tool, otherwise platform is its ID. */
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
    int global_scope; /* Search matches span the full catalog. */
    int global_parent; /* Details opened from Global Results returns there. */
    /* Saved global query, separate from platform search. */
    char global_query[PF_LAUNCHER_QUERY_MAX+1u];
    uint32_t global_query_length; /* Saved global query length. */
    int global_hide_other_languages; /* Saved global language filter. */
    pf_gaming_state *gaming; /* Caller-owned; NULL disables favorites. */
    pf_launcher_saved_list *saved_list; /* Both scratch and gaming enable the Platforms links. */
    uint32_t saved_index; /* Zero-based, also zero when empty. */
    int saved_parent; /* Favorites or Recent when Details came from a saved list. */
    int confirm_remove; /* Confirming removal of the focused missing favorite. */
    const char *rom_root_id; /* NULL selects the STORAGE contract default, "main". */
    int gaming_dirty; /* App clears after attempting persistence. */
    pf_gs_status gaming_save_status; /* App supplies last save result; zero is OK. */
    unsigned details_focus; /* 0 Favorite, 1 Play. */
    /* Last favorite result; A on a FAVORITE shown unavailable latches INVALID. */
    pf_gs_status gaming_action_status;
    uint32_t details_record; /* Catalog record Details was opened on. */
    /* Identity of that record on entry: its Q07 ID, or "-:<system>:<root length>:<root>:<path>"
     * when it has none. Details stays open, and acts, only while the record still has exactly
     * this identity, whatever happens to the parent list. */
    union {
        char details_id[PF_GS_MAX_GAME_ID+1u];
        char app_directory[256]; /* Raw PFA1 identity while app Details is open. */
        char saved_focus_id[PF_GS_MAX_GAME_ID+1u]; /* Active on Favorites and Recent. */
    };
    int details_id_ok; /* details_id is a Q07 ID, else the fallback key above. */
    /* Parent row Details was opened from, and for Games the platform and platform filter on
     * entry: B restores them, and returns to that row while it still holds the bound game. */
    uint32_t details_row;
    unsigned details_platform;
    char details_query[PF_LAUNCHER_QUERY_MAX+1u];
    uint32_t details_query_length;
    int details_hide_other_languages;
    /* Store attached on entry and whether it validated then; another store, or one invalid
     * on entry, keeps FAVORITE unavailable for the visit. pf_launcher_gaming_changed()
     * clears it, so a store replaced during Details must be reported before it is freed. */
    const pf_gaming_state *details_store;
    int details_store_ok;
    /* Store as seen on entry or after Details' own toggle; a change made elsewhere during
     * the visit keeps FAVORITE unavailable until re-entry. */
    uint64_t details_revision;
    uint32_t details_favorites;
    int details_favorite;
    const pf_emulator_map *emulators; /* Borrowed parsed map and immutable backing bytes. */
    /* Optional Q31 discovery result (borrowed). When set, Details Play explains why no
     * emulator can start the game; the caller keeps it current. NULL keeps Q24 reasons. */
    const pf_emu_registry *emulator_registry;
    int play_requested; /* Remains set until pf_launcher_play_finished. */
    uint32_t play_record;
    uint32_t play_system;
    size_t play_path_offset; /* Relative ROM path within play_id. */
    char play_id[PF_GS_MAX_GAME_ID + 1u];
    char play_reason[48]; /* Reason latched by the last disabled A in this visit. */
    char last_play_id[PF_GS_MAX_GAME_ID + 1u];
    pf_gs_outcome last_play_outcome;
    pf_apps_status apps_status;
    pf_registry registry;
    uint32_t app_index;
    /* Optional caller-owned, zero-initialized state. NULL preserves the offline Mode screen.
     * The caller serializes access and clears private data before releasing the menu. */
    pf_connected_menu *connected_menu;
} pf_launcher;
/* READY copies an opened view. Keep its bytes immutable and alive until replacement.
 * OFF detaches. The other statuses explain an unsuccessful open on the Applications card. */
void pf_launcher_set_registry(pf_launcher *state, pf_apps_status status, const pf_registry *view);
void pf_launcher_play_finished(pf_launcher *state, pf_runtime_status status,
                               pf_runtime_result result);
void pf_launcher_input(pf_launcher *state, pf_action action);
/* Report every gaming-store change made outside pf_launcher_input (API edits, load,
 * repair, another writer) before the next input or draw, and a replaced store before
 * freeing it. An open saved list refreshes immediately; open Details keeps FAVORITE
 * unavailable until re-entry. Without a report, Details still detects in-place
 * gaming-state API changes through the store revision and accepts its own toggles. */
void pf_launcher_gaming_changed(pf_launcher *state);
void pf_launcher_draw(pf_surface *surface, const pf_launcher *state);
pf_screen pf_launcher_screen(const pf_launcher *state);
/* Lowercase stable names for traces and tests ("home", "games", "accept", ...). */
const char *pf_launcher_screen_name(pf_screen screen);
/* Same as pf_action_name(); kept for existing callers. */
const char *pf_launcher_action_name(pf_action action);
#endif
