#define _POSIX_C_SOURCE 200809L
#include "monotonic_clock.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
int main(void){
    uint64_t first,now;
    assert(!pf_monotonic_ms(0));
    assert(pf_monotonic_ms(&first));
    now=first;
    for(unsigned i=0;i<1000;i++){
        uint64_t next;
        assert(pf_monotonic_ms(&next)&&next>=now);
        now=next;
    }
    const struct timespec delay={0,20000000};
    assert(!nanosleep(&delay,0));
    assert(pf_monotonic_ms(&now)&&now>=first&&now-first>=10);
    puts("PASS monotonic clock: nondecreasing samples and elapsed sleep");
    return 0;
}
