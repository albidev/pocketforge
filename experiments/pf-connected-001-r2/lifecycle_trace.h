#ifndef PF_LIFECYCLE_TRACE_H
#define PF_LIFECYCLE_TRACE_H
#include "sleep_observer.h"
#include <stdint.h>
typedef struct {
    uint64_t last_ms,max_gap_ms;
    unsigned samples,clock_error;
} pf_trace_clock;
typedef struct {
    pf_trace_clock worker,owner;
    pf_sleep_flag last;
    unsigned sleep_seen,wake_seen;
    unsigned samples_without_owner,max_samples_without_owner;
} pf_lifecycle_trace;
/* Wall-clock diagnostics only. A gap is not a verified suspend signal. */
void pf_trace_tick(pf_trace_clock *,uint64_t now);
void pf_trace_owner(pf_lifecycle_trace *,uint64_t now);
void pf_trace_sample(pf_lifecycle_trace *,uint64_t now,pf_sleep_flag flag);
uint64_t pf_trace_now(void);
#endif
