#ifndef PF_STATUS_WORKER_H
#define PF_STATUS_WORKER_H
#include <pthread.h>
#include "status_poll_policy.h"
#include "pf_connected.h"

/* Standalone worker candidate; no USB or network backend in this slice.
 * The owner thread alone calls the public functions. The source must be
 * a bounded status-only operation, with its own lifetime through join. */
typedef struct {
    pf_net_report net;
    pf_wifi_detail wifi;
} pf_status_sample;
/* 1: sample; 0: failed; 2: confirmed drain/close without a new request
 * (supervised walk-test source only); negative pf_net_result values are
 * failure categories, never retry permission. All other results fail closed. */
#define PF_STATUS_SOURCE_PREPARED 2
#define PF_WALK_PREPARED_RETRIES 2u
typedef int (*pf_status_sample_source)(void *,pf_poll_view,pf_status_sample *);
typedef enum {
    PF_STATUS_WORK_FAILED, PF_STATUS_WORK_OK, PF_STATUS_WORK_CANCELLED,
    PF_STATUS_WORK_PREPARED
} pf_status_work_outcome;
typedef struct {
    uint64_t ticket;
    pf_poll_view view;
    pf_status_work_outcome outcome;
    pf_status_sample sample;
#ifdef PF_R2_WALK_TEST
    pf_net_result error;
#endif
} pf_status_work_result;
typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pf_status_sample_source source;
    void *context;
    pf_status_work_result slot;
    unsigned state, cancelled, stopping, initialized;
} pf_status_worker;

int pf_status_worker_init(pf_status_worker *,pf_status_sample_source,void *);
int pf_status_worker_submit(pf_status_worker *,pf_poll_view,uint64_t ticket);
/* Cancel invalidates the result, not a syscall already in progress.
 * The slot is not reusable until its terminal result has been taken. */
void pf_status_worker_cancel(pf_status_worker *);
int pf_status_worker_take(pf_status_worker *,pf_status_work_result *);
/* Join before freeing the source/context or unloading code. May wait for
 * the source to return; no claim of bounded shutdown for an arbitrary source. */
void pf_status_worker_destroy(pf_status_worker *);
#endif
