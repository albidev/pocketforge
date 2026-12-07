#ifndef PF_GAMING_STATE_HOOKS_H
#define PF_GAMING_STATE_HOOKS_H
/* Test seam for sdk/src/gaming_state.c, not part of the public SDK: tests replace the
 * slot read call to inject a read error beside a valid peer slot. */
#include <sys/types.h>
typedef ssize_t (*pf_gs_read_fn)(int fd, void *data, size_t length);
/* Replaces the slot read call; NULL restores read(2). */
void pf_gs_set_read_fn(pf_gs_read_fn fn);
#endif
