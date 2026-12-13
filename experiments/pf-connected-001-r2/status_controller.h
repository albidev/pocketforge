#ifndef PF_STATUS_CONTROLLER_H
#define PF_STATUS_CONTROLLER_H
#include "status_worker.h"
#define PF_CONTINUOUS_PREP_RECHECK_MS UINT64_C(250)

/* Foreground presentation coordinator, tested with a synthetic source only.
 * Owner thread exclusively owns the worker and calls step/apply. The owner
 * must join/destroy the worker before resetting the controller or freeing its
 * source context. No runtime gate is inferred from frame cadence or USB data. */
typedef struct {
    pf_status_poll policy;
    pf_status_sample cached;
    pf_status_ui ui;
    pf_usb_snapshot snapshot;
    unsigned active;
#ifdef PF_R2_WALK_TEST
    unsigned prepared_retry;
    pf_net_result error;
#endif
} pf_status_controller;

void pf_status_controller_init(pf_status_controller *);
/* Gate must be explicitly supplied by a verified lifecycle adapter.
 * With gate false, no work is submitted and an already manual sample is untouched.
 * Outstanding invalidated work must finish before the worker can be reused. */
void pf_status_controller_step(pf_status_controller *,pf_status_worker *,
                               pf_poll_view,int gate,int awake,int board_present,
                               int manual,uint64_t now);
/* Only apply to the exact matching local status page; no other UI state
 * or action is modified. Clears previous automatic presentation on gate
 * withdrawal; an already manual view is untouched. While policy.pending,
 * a caller must not run a separate manual source. */
int pf_status_controller_apply(const pf_status_controller *,pf_connected_menu *);
#endif
