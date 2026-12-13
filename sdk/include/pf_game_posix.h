#ifndef PF_GAME_POSIX_H
#define PF_GAME_POSIX_H

/* Q30 host POSIX backend for pf_game_session: Q07 file probes, the pf_save POSIX backend and
 * the Q21 process adapter. Host/desktop only; a device backend replaces this file. */
#include "pf_game_session.h"
#include "pf_process.h"

typedef struct {
    pf_process process; /* adapter state for the current launch */
} pf_game_posix;

/* Registry probe: pf_storage_join (no symlink hops) + stat; executables also need X_OK. */
pf_emu_probe_result pf_game_posix_probe(void *context, pf_emu_role role, const char *root,
                                        pf_emulator_span relative);
/* Fills host with POSIX callbacks bound to posix. posix must outlive the session's launch. */
void pf_game_posix_host(pf_game_posix *posix, pf_game_host *host);

#endif
