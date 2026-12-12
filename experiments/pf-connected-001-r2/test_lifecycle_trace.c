#include "lifecycle_trace.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    pf_lifecycle_trace t={0};
    pf_trace_owner(&t,1000);pf_trace_sample(&t,1000,PF_SLEEP_FLAG_CLEAR);
    pf_trace_owner(&t,1010);pf_trace_sample(&t,1100,PF_SLEEP_FLAG_SET);
    pf_trace_sample(&t,1200,PF_SLEEP_FLAG_SET);pf_trace_sample(&t,1300,PF_SLEEP_FLAG_CLEAR);
    pf_trace_owner(&t,1400);
    assert(t.sleep_seen&&t.wake_seen&&t.max_samples_without_owner==3);
    assert(t.owner.max_gap_ms==390&&t.worker.max_gap_ms==100);
    pf_trace_sample(&t,4300,PF_SLEEP_UNKNOWN);
    assert(t.worker.max_gap_ms==3000);
    pf_trace_sample(&t,4200,PF_SLEEP_FLAG_CLEAR);
    assert(t.worker.clock_error);
    pf_trace_owner(&t,0);assert(t.owner.clock_error);
    t=(pf_lifecycle_trace){0};
    pf_trace_sample(&t,1,PF_SLEEP_FLAG_SET);
    pf_trace_sample(&t,2,PF_SLEEP_UNKNOWN);
    pf_trace_sample(&t,3,PF_SLEEP_FLAG_CLEAR);
    assert(t.sleep_seen&&!t.wake_seen);
    puts("PASS lifecycle trace: independent gaps, flags, clock regression, unknown transition");
    return 0;
}
