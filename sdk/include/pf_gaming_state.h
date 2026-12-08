#ifndef PF_GAMING_STATE_H
#define PF_GAMING_STATE_H
#include <stddef.h>
#include <stdint.h>
#include "pf_storage.h"

#define PF_GS_MAX_FAVORITES 1000u
#define PF_GS_MAX_HISTORY 100u
#define PF_GS_MAX_GAME_ID 1067u
#define PF_GS_MAX_FILE_SIZE 1179264u
#define PF_GS_SCHEMA_VERSION 1u

typedef enum {
    PF_GS_OK = 0,
    PF_GS_EMPTY = 1,
    PF_GS_FALLBACK = 2,
    PF_GS_CORRUPT = 3,
    PF_GS_UNSUPPORTED = 4,
    PF_GS_IO = 5,
    PF_GS_READ_ONLY = 6,
    PF_GS_INVALID = 7,
    PF_GS_OVERFLOW = 8
} pf_gs_status;

typedef enum {
    PF_GS_SUCCESS = 0,
    PF_GS_FAILED = 1,
    PF_GS_CANCELLED = 2
} pf_gs_outcome;

typedef struct {
    char game_id[PF_GS_MAX_GAME_ID + 1u];
} pf_gs_favorite;

typedef struct {
    uint32_t play_count;
    uint32_t last_seq;
    char game_id[PF_GS_MAX_GAME_ID + 1u];
} pf_gs_history_entry;

/* Fixed-capacity caller-owned state, approximately 1.18 MB. Callers must
 * allocate statically or on the heap, never as an automatic local. No internal
 * allocation; init/free delimit use. */
typedef struct {
    uint32_t generation;
    uint32_t next_seq;
    size_t favorite_count;
    size_t history_count;
    pf_gs_favorite favorites[PF_GS_MAX_FAVORITES];
    pf_gs_history_entry history[PF_GS_MAX_HISTORY];
    /* Process-local change token. Compare for equality, see GAMING_STATE.md. */
    uint64_t revision;
} pf_gaming_state;

typedef int (*pf_gs_catalog_contains_fn)(const char *game_id, void *context);

typedef struct {
    size_t favorites_unmatched;
    size_t history_unmatched;
} pf_gs_unmatched;

void pf_gs_init(pf_gaming_state *state);
void pf_gs_free(pf_gaming_state *state);
pf_gs_status pf_gs_load(pf_gaming_state *state, const char *gaming_root);
int pf_gs_is_favorite(const pf_gaming_state *state, const char *game_id);
pf_gs_status pf_gs_set_favorite(pf_gaming_state *state, const char *game_id,
                                int enabled);
pf_gs_status pf_gs_record_play(pf_gaming_state *state, const char *game_id,
                               pf_gs_outcome outcome);
const pf_gs_favorite *pf_gs_favorite_at(const pf_gaming_state *state,
                                         size_t index);
const pf_gs_history_entry *pf_gs_history_at(const pf_gaming_state *state,
                                             size_t index);
pf_gs_status pf_gs_count_unmatched(const pf_gaming_state *state,
                                   pf_gs_catalog_contains_fn contains,
                                   void *context, pf_gs_unmatched *out);
/* Revalidates disk generations then writes the other slot (single writer/root). */
pf_gs_status pf_gs_save(const pf_gaming_state *state, const char *gaming_root);
const char *pf_gs_status_name(pf_gs_status status);
#endif
