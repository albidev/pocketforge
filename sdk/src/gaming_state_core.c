/* Pure C11 half of the gaming state (GAMING_STATE.md): validation and in-memory
 * favorites/history. No filesystem calls; load/save live in gaming_state.c. */
#include "pf_gaming_state.h"
#include "gaming_state_internal.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

int pf_gs_valid_id(const char *id)
{
    const char *root;
    const char *system;
    const char *path;
    char root_id[PF_STORAGE_MAX_ROOT_ID + 1u];
    char derived[PF_GS_MAX_GAME_ID + 1u];
    char *end;
    unsigned long number;
    size_t root_length;
    size_t path_length;
    /* Caller-owned arrays may lack a terminator: bound the scan before any string call. */
    if (!id || !memchr(id, '\0', PF_GS_MAX_GAME_ID + 1u)) {
        return 0;
    }
    /* Q07 IDs may contain CR/LF, but one store line cannot carry them. */
    if (strncmp(id, "game:v1:", 8) != 0 || strpbrk(id, "\r\n")) {
        return 0;
    }
    root = id + 8;
    system = strchr(root, ':');
    if (!system || system == root) {
        return 0;
    }
    root_length = (size_t)(system - root);
    if (root_length > PF_STORAGE_MAX_ROOT_ID) {
        return 0;
    }
    memcpy(root_id, root, root_length);
    root_id[root_length] = '\0';
    system++;
    path = strchr(system, ':');
    if (!path || path == system || (system[0] == '0' && path > system + 1)) {
        return 0;
    }
    errno = 0;
    number = strtoul(system, &end, 10);
    if (errno || end != path || number >= PF_STORAGE_SYSTEM_COUNT) {
        return 0;
    }
    path++;
    path_length = strlen(path);
    if (path_length > PF_STORAGE_MAX_RELATIVE) {
        return 0;
    }
    if (pf_storage_game_id(root_id, (uint32_t)number, path, path_length,
                           derived, sizeof derived) != PF_STORAGE_OK) {
        return 0;
    }
    return strcmp(id, derived) == 0;
}

static int compare_favorite(const void *left, const void *right)
{
    const pf_gs_favorite *a = left;
    const pf_gs_favorite *b = right;
    return strcmp(a->game_id, b->game_id);
}

#ifndef PF_GS_TEST_REVISION_SEED
#define PF_GS_TEST_REVISION_SEED 0
#endif

/* A flag protects separate stores without requiring native 64-bit atomics on MIPS32. */
uint64_t pf_gs_next_revision(void)
{
    static atomic_flag lock = ATOMIC_FLAG_INIT;
    static uint64_t last = PF_GS_TEST_REVISION_SEED;
    while (atomic_flag_test_and_set_explicit(&lock, memory_order_acquire)) {
    }
    uint64_t revision = ++last;
    atomic_flag_clear_explicit(&lock, memory_order_release);
    return revision;
}

void pf_gs_init(pf_gaming_state *state)
{
    if (state) {
        memset(state, 0, sizeof *state);
        state->next_seq = 1u;
        state->revision = pf_gs_next_revision();
    }
}

void pf_gs_free(pf_gaming_state *state)
{
    pf_gs_init(state);
}

const char *pf_gs_status_name(pf_gs_status status)
{
    static const char *names[] = {
        "OK", "EMPTY", "FALLBACK", "CORRUPT", "UNSUPPORTED",
        "IO", "READ_ONLY", "INVALID", "OVERFLOW"
    };
    if (status < PF_GS_OK || status > PF_GS_OVERFLOW) {
        return "INVALID";
    }
    return names[status];
}

/* Caller-owned states are checked before any mutation or write. */
pf_gs_status pf_gs_validate_state(const pf_gaming_state *state)
{
    if (state->favorite_count > PF_GS_MAX_FAVORITES ||
        state->history_count > PF_GS_MAX_HISTORY || !state->next_seq) {
        return PF_GS_INVALID;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!pf_gs_valid_id(state->favorites[i].game_id) ||
            (i && strcmp(state->favorites[i - 1u].game_id,
                         state->favorites[i].game_id) >= 0)) {
            return PF_GS_INVALID;
        }
    }
    for (size_t i = 0; i < state->history_count; i++) {
        const pf_gs_history_entry *entry = &state->history[i];
        if (!pf_gs_valid_id(entry->game_id) || !entry->play_count || !entry->last_seq ||
            entry->last_seq >= state->next_seq ||
            (i && state->history[i - 1u].last_seq <= entry->last_seq)) {
            return PF_GS_INVALID;
        }
        for (size_t j = 0; j < i; j++) {
            if (!strcmp(state->history[j].game_id, entry->game_id)) {
                return PF_GS_INVALID;
            }
        }
    }
    return PF_GS_OK;
}

int pf_gs_is_favorite(const pf_gaming_state *state, const char *game_id)
{
    /* Cheap bounds only: this runs per visible row. Compares stay inside each array. */
    if (!state || !pf_gs_valid_id(game_id) || state->favorite_count > PF_GS_MAX_FAVORITES) {
        return 0;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!strncmp(state->favorites[i].game_id, game_id, PF_GS_MAX_GAME_ID + 1u)) {
            return 1;
        }
    }
    return 0;
}

pf_gs_status pf_gs_set_favorite(pf_gaming_state *state, const char *game_id,
                                int enabled)
{
    size_t index;
    if (!state || !pf_gs_valid_id(game_id) || (enabled != 0 && enabled != 1) ||
        pf_gs_validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    for (index = 0; index < state->favorite_count; index++) {
        if (!strcmp(state->favorites[index].game_id, game_id)) {
            break;
        }
    }
    if (enabled && index == state->favorite_count) {
        if (state->favorite_count == PF_GS_MAX_FAVORITES) {
            return PF_GS_INVALID;
        }
        strcpy(state->favorites[state->favorite_count++].game_id, game_id);
        qsort(state->favorites, state->favorite_count, sizeof state->favorites[0],
              compare_favorite);
    } else if (!enabled && index < state->favorite_count) {
        for (size_t i = index + 1u; i < state->favorite_count; i++) {
            state->favorites[i - 1u] = state->favorites[i];
        }
        memset(&state->favorites[--state->favorite_count], 0,
               sizeof state->favorites[0]);
    } else {
        return PF_GS_OK;
    }
    state->revision = pf_gs_next_revision();
    return PF_GS_OK;
}

pf_gs_status pf_gs_record_play(pf_gaming_state *state, const char *game_id,
                               pf_gs_outcome outcome)
{
    size_t index;
    if (!state || !pf_gs_valid_id(game_id) || outcome < PF_GS_SUCCESS ||
        outcome > PF_GS_CANCELLED || pf_gs_validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    if (outcome != PF_GS_SUCCESS) {
        return PF_GS_OK;
    }
    if (state->next_seq == UINT32_MAX) {
        return PF_GS_OVERFLOW;
    }
    for (index = 0; index < state->history_count; index++) {
        if (!strcmp(state->history[index].game_id, game_id)) {
            break;
        }
    }
    if (index == state->history_count && state->history_count == PF_GS_MAX_HISTORY) {
        index = state->history_count - 1u;
    } else if (index == state->history_count) {
        state->history_count++;
    }
    pf_gs_history_entry *entry = &state->history[index];
    if (!strcmp(entry->game_id, game_id)) {
        if (entry->play_count != UINT32_MAX) {
            entry->play_count++;
        }
    } else {
        memset(entry, 0, sizeof *entry);
        entry->play_count = 1u;
        strcpy(entry->game_id, game_id);
    }
    entry->last_seq = state->next_seq++;
    size_t position = index;
    uint32_t recorded_seq = entry->last_seq;
    while (position > 0 && state->history[position - 1u].last_seq < recorded_seq) {
        pf_gs_history_entry swap = state->history[position - 1u];
        state->history[position - 1u] = state->history[position];
        state->history[position] = swap;
        position--;
    }
    state->revision = pf_gs_next_revision();
    return PF_GS_OK;
}

const pf_gs_favorite *pf_gs_favorite_at(const pf_gaming_state *state,
                                         size_t index)
{
    /* A count above capacity reads as empty, like is_favorite. */
    return state && state->favorite_count <= PF_GS_MAX_FAVORITES &&
        index < state->favorite_count ? &state->favorites[index] : NULL;
}

const pf_gs_history_entry *pf_gs_history_at(const pf_gaming_state *state,
                                             size_t index)
{
    return state && state->history_count <= PF_GS_MAX_HISTORY &&
        index < state->history_count ? &state->history[index] : NULL;
}

pf_gs_status pf_gs_count_unmatched(const pf_gaming_state *state,
                                   pf_gs_catalog_contains_fn contains,
                                   void *context, pf_gs_unmatched *out)
{
    pf_gs_unmatched result = {0, 0};
    if (!state || !contains || !out || pf_gs_validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    /* The callback may alias the state: scan only the counts validated above. */
    const size_t favorite_count = state->favorite_count;
    const size_t history_count = state->history_count;
    for (size_t i = 0; i < favorite_count; i++) {
        if (!contains(state->favorites[i].game_id, context)) {
            result.favorites_unmatched++;
        }
    }
    for (size_t i = 0; i < history_count; i++) {
        if (!contains(state->history[i].game_id, context)) {
            result.history_unmatched++;
        }
    }
    *out = result;
    return PF_GS_OK;
}
