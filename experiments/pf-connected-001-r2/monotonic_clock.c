#define _POSIX_C_SOURCE 200809L
#include "monotonic_clock.h"
#include <time.h>
int pf_monotonic_ms(uint64_t *out){
    if(!out)return 0;
    *out=0;
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)||t.tv_sec<0||t.tv_nsec<0||t.tv_nsec>=1000000000L)return 0;
    uint64_t sec=(uint64_t)t.tv_sec,ms=(uint64_t)t.tv_nsec/1000000u;
    if(sec>(UINT64_MAX-ms)/1000u)return 0;
    *out=sec*1000u+ms;
    return 1;
}
