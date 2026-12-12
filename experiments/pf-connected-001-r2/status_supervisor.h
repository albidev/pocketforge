#ifndef PF_STATUS_SUPERVISOR_H
#define PF_STATUS_SUPERVISOR_H
#include "status_worker.h"
#include <stdbool.h>

/* In-memory contract, not a wire format. One trusted local supervisor owns
 * the lease and assigns epochs; callers cannot manufacture cleanup evidence.
 * No processes, device access, timers or threads are started here. */
#define PF_SUPERVISOR_CLIENT_BUDGET_MS UINT64_C(2000)
typedef struct {
    uint64_t epoch,client,ticket;
    pf_poll_view view;
} pf_status_token;
typedef enum { PF_SUP_BLOCKED, PF_SUP_IDLE, PF_SUP_BUSY, PF_SUP_DRAINING, PF_SUP_QUARANTINED } pf_sup_phase;
typedef struct {
    pf_sup_phase phase;
    uint64_t epoch,client,sequence;
    bool attached;
    pf_status_token current;
} pf_status_supervisor;
typedef struct {
    pf_status_token token;
    pf_status_work_outcome outcome;
    pf_status_sample sample;
} pf_supervisor_reply;
typedef enum { PF_CLEANUP_UNCONFIRMED, PF_CLEANUP_CONFIRMED } pf_cleanup_evidence;

bool pf_supervisor_init(pf_status_supervisor *,uint64_t epoch,bool exclusive_lease);
uint64_t pf_supervisor_attach(pf_status_supervisor *);
void pf_supervisor_disconnect(pf_status_supervisor *,uint64_t client);
bool pf_supervisor_begin(pf_status_supervisor *,uint64_t client,pf_poll_view,pf_status_token *);
bool pf_supervisor_cancel(pf_status_supervisor *,pf_status_token);
void pf_supervisor_lease_lost(pf_status_supervisor *);
/* Returns true only for a deliverable terminal reply. A matching confirmed
 * cleanup can free a draining slot without publishing any result. */
bool pf_supervisor_finish(pf_status_supervisor *,pf_status_token,pf_cleanup_evidence,
                          pf_status_work_outcome,const pf_status_sample *,pf_supervisor_reply *);

typedef struct {
    bool pending;
    uint64_t epoch,client,last_ms,deadline_ms,last_ticket;
    pf_status_token token;
} pf_status_client;
bool pf_status_client_bind(pf_status_client *,uint64_t epoch,uint64_t client);
bool pf_status_client_arm(pf_status_client *,pf_status_token,bool clock_ok,uint64_t now);
bool pf_status_client_tick(pf_status_client *,bool eligible,bool clock_ok,uint64_t now);
void pf_status_client_cancel(pf_status_client *);
/* Eligibility and clock must hold at consumption. No wait or reap in client. */
bool pf_status_client_take(pf_status_client *,const pf_supervisor_reply *,bool eligible,bool clock_ok,
                            uint64_t now,pf_supervisor_reply *);
#endif
