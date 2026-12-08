#ifndef PF_GAMING_STATE_INTERNAL_H
#define PF_GAMING_STATE_INTERNAL_H
/* Shared by sdk/src/gaming_state_core.c and sdk/src/gaming_state.c; not public SDK. */
#include "pf_gaming_state.h"
/* Canonical Q07 game ID that one store line can hold (no CR/LF). */
int pf_gs_valid_id(const char *id);
/* Caller-owned states are checked before any mutation or write. */
pf_gs_status pf_gs_validate_state(const pf_gaming_state *state);
/* Fresh process-local token, including for init on uninitialized storage. */
uint64_t pf_gs_next_revision(void);
#endif
