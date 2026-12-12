#include "lifecycle_trace.h"
#include <limits.h>
#include <sys/time.h>
uint64_t pf_trace_now(void){
    struct timeval t;
    if(gettimeofday(&t,0)||t.tv_sec<0||t.tv_usec<0||t.tv_usec>=1000000)return 0;
    return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_usec/1000u;
}
void pf_trace_tick(pf_trace_clock *c,uint64_t now){
    if(!now||(c->last_ms&&now<c->last_ms)){c->clock_error=1;c->last_ms=0;return;}
    if(c->last_ms&&now-c->last_ms>c->max_gap_ms)c->max_gap_ms=now-c->last_ms;
    c->last_ms=now;
    if(c->samples<UINT_MAX)++c->samples;
}
void pf_trace_owner(pf_lifecycle_trace *t,uint64_t now){
    pf_trace_tick(&t->owner,now);
    t->samples_without_owner=0;
}
void pf_trace_sample(pf_lifecycle_trace *t,uint64_t now,pf_sleep_flag flag){
    pf_trace_tick(&t->worker,now);
    if(t->samples_without_owner<UINT_MAX)++t->samples_without_owner;
    if(t->samples_without_owner>t->max_samples_without_owner)t->max_samples_without_owner=t->samples_without_owner;
    if(flag==PF_SLEEP_FLAG_SET)t->sleep_seen=1;
    if(t->last==PF_SLEEP_FLAG_SET&&flag==PF_SLEEP_FLAG_CLEAR)t->wake_seen=1;
    t->last=flag;
}
