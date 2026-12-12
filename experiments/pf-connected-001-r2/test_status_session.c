#include "status_session.h"
#include <assert.h>
#include <stdio.h>
static pf_status_lifecycle signal_at(uint64_t ms){return (pf_status_lifecycle){1,1,1,ms};}
static int step(pf_status_session *s,uint64_t t,int toggle){
    return pf_status_session_step(s,PF_POLL_WIFI,signal_at(t),toggle,0,0);
}
int main(void){
    pf_status_session s={0};
    assert(!step(&s,0,0));
    assert(!pf_status_session_step(&s,PF_POLL_WIFI,(pf_status_lifecycle){0},1,0,0));
    assert(!pf_status_session_step(&s,PF_POLL_WIFI,signal_at(0),1,1,0));
    assert(step(&s,100,1));
    for(uint64_t t=1100;t<60100;t+=1000)assert(step(&s,t,0));
    assert(!step(&s,60100,0)&&!step(&s,61100,0));
    assert(step(&s,62000,1)&&!step(&s,62001,1)&&!step(&s,62002,0));
    assert(step(&s,63000,1));
    assert(!pf_status_session_step(&s,PF_POLL_DETAILS,signal_at(63001),0,1,0));
    assert(!step(&s,63002,0));
    assert(step(&s,64000,1));
    assert(!pf_status_session_step(&s,PF_POLL_WIFI,signal_at(64001),0,0,1));
    assert(!step(&s,64002,0));
    assert(step(&s,65000,1));
    assert(!pf_status_session_step(&s,PF_POLL_WIFI,(pf_status_lifecycle){1,0,1,65001},0,0,0));
    assert(!step(&s,65002,0));
    assert(step(&s,66000,1));
    assert(!pf_status_session_step(&s,PF_POLL_WIFI,(pf_status_lifecycle){1,1,0,66001},0,0,0));
    assert(!step(&s,66002,0));
    assert(step(&s,67000,1)&&!step(&s,69001,0)&&!step(&s,69002,0));
    assert(step(&s,70000,1)&&!step(&s,69999,0));
    assert(step(&s,UINT64_MAX-2,1)&&step(&s,UINT64_MAX,0)&&!step(&s,0,0));
    puts("PASS explicit bounded status session: expiry, stop, view, error, lifecycle, clock, no rearm");
    return 0;
}
