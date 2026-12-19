#ifndef PF_R8_COLLECTOR_H
#define PF_R8_COLLECTOR_H
#include "../b10r7/session.h"

typedef struct {
    r5_packet messages[11];
    unsigned count, queued;
    enum r7_result result;
} snapshot;

typedef struct {
    enum r7_result result;
    unsigned acked, claims, releases, opens, closes, sends;
    char wire[11 * 9];
} delivery;

enum outcome { REPORTED, DEADLINE, WORKER_ERROR };
typedef struct {
    enum outcome state;
    int reaped;
    delivery reply; /* Only valid when state == REPORTED. */
} outcome;

/* One process per session. The fixture driver gets the snapshot before
 * the collector waits for delivery. Only the worker gets the USB gate. */
typedef delivery (*worker_fn)(int queue, int gate);
int supervise(int input, int gate, worker_fn worker, r7_limits limits,
              unsigned drain_ms);
/* Standalone relay. Keep results local, never reply on the input channel.
 * No test gate. Both output objects are required and valid on return 0 or 1. */
int supervise_local(int input, worker_fn worker, r7_limits limits, unsigned drain_ms,
                    snapshot *trace, outcome *result);
#endif
