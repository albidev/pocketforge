#ifndef PF_STATUS_POLL_POLICY_H
#define PF_STATUS_POLL_POLICY_H
#include <stdint.h>

/* Pure foreground UI scheduling model. No clock, threads, USB or network I/O.
 * Only these three read-only local status views are represented. */
typedef enum { PF_POLL_NONE, PF_POLL_WIFI, PF_POLL_TAILNET, PF_POLL_DETAILS } pf_poll_view;
#define PF_POLL_INTERVAL_MS UINT64_C(5000)
#define PF_POLL_STALE_MS UINT64_C(15000)
typedef struct {
    pf_poll_view view;
    unsigned eligible, pending, accept_result, paused, valid;
    uint64_t now, last_completion, sample_time, ticket;
} pf_status_poll;

void pf_status_poll_init(pf_status_poll *p);
void pf_status_poll_context(pf_status_poll *p,pf_poll_view view,int awake,
                            int board_present,int worker_ready,uint64_t now);
/* Returns a nonzero ticket only when one mock read may be scheduled.
 * Manual A coalesces while busy. No retry is queued. */
uint64_t pf_status_poll_request(pf_status_poll *p,int manual);
/* Result applies only to the same eligible view and outstanding ticket. */
int pf_status_poll_complete(pf_status_poll *p,uint64_t ticket,int success,uint64_t now);
int pf_status_poll_fresh(const pf_status_poll *p);
#endif
