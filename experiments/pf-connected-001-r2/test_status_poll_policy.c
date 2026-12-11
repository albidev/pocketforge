#include "status_poll_policy.h"
#include <assert.h>
#include <stdio.h>
static void context(pf_status_poll *p,pf_poll_view view,uint64_t now){
    pf_status_poll_context(p,view,1,1,1,now);
}
int main(void){
    pf_status_poll p;
    pf_status_poll_init(&p);
    context(&p,PF_POLL_NONE,0);
    assert(!pf_status_poll_request(&p,1));
    context(&p,PF_POLL_WIFI,10);
    context(&p,PF_POLL_WIFI,5009);
    assert(!pf_status_poll_request(&p,0));
    context(&p,PF_POLL_WIFI,5010);
    uint64_t a=pf_status_poll_request(&p,0);
    assert(a&&!pf_status_poll_request(&p,0)&&!pf_status_poll_request(&p,1));
    assert(!pf_status_poll_complete(&p,a+1,1,5020)&&p.pending);
    assert(pf_status_poll_complete(&p,a,1,5100)&&pf_status_poll_fresh(&p));
    assert(!pf_status_poll_complete(&p,a,1,5100));
    context(&p,PF_POLL_WIFI,10099);
    assert(!pf_status_poll_request(&p,0));
    context(&p,PF_POLL_WIFI,10100);
    a=pf_status_poll_request(&p,0);assert(a);
    context(&p,PF_POLL_WIFI,20100);
    assert(!pf_status_poll_fresh(&p)&&!pf_status_poll_request(&p,1));
    assert(pf_status_poll_complete(&p,a,0,20200)&&!pf_status_poll_fresh(&p));
    context(&p,PF_POLL_WIFI,50000);
    assert(!pf_status_poll_request(&p,0));
    a=pf_status_poll_request(&p,1);assert(a);
    assert(pf_status_poll_complete(&p,a,1,50100)&&pf_status_poll_fresh(&p));
    a=pf_status_poll_request(&p,1);assert(a);
    context(&p,PF_POLL_TAILNET,50200);
    assert(!pf_status_poll_fresh(&p)&&!pf_status_poll_request(&p,1));
    assert(!pf_status_poll_complete(&p,a,1,50300)&&!p.pending);
    a=pf_status_poll_request(&p,1);assert(a);
    pf_status_poll_context(&p,PF_POLL_TAILNET,1,0,1,50400);
    assert(!pf_status_poll_request(&p,1)&&!pf_status_poll_fresh(&p));
    context(&p,PF_POLL_TAILNET,60000);
    assert(!pf_status_poll_request(&p,1));
    assert(!pf_status_poll_complete(&p,a,1,60100));
    assert(!pf_status_poll_request(&p,0));
    a=pf_status_poll_request(&p,1);assert(a);
    assert(pf_status_poll_complete(&p,a,1,60200));
    pf_status_poll_context(&p,PF_POLL_TAILNET,0,1,1,60300);
    assert(!pf_status_poll_request(&p,1)&&!pf_status_poll_fresh(&p));
    context(&p,PF_POLL_TAILNET,70000);
    assert(!pf_status_poll_request(&p,0));
    pf_status_poll_context(&p,PF_POLL_DETAILS,1,1,0,70100);
    assert(!pf_status_poll_request(&p,1));
    context(&p,PF_POLL_DETAILS,70200);
    assert(!pf_status_poll_request(&p,0));
    a=pf_status_poll_request(&p,1);assert(a);
    context(&p,PF_POLL_NONE,70300);
    assert(!pf_status_poll_complete(&p,a,1,70400));
    assert(!pf_status_poll_request(&p,0));
    context(&p,PF_POLL_DETAILS,80000);
    a=pf_status_poll_request(&p,1);assert(a);
    assert(pf_status_poll_complete(&p,a,1,80100));
    context(&p,PF_POLL_DETAILS,79000);
    assert(!pf_status_poll_fresh(&p)&&!pf_status_poll_request(&p,0));
    p.ticket=UINT64_MAX;
    assert(!pf_status_poll_request(&p,1));
    puts("PASS foreground status polling policy: timing, single flight, stale, failure, navigation, disconnect, standby, worker unavailable, clock rollback and ticket exhaustion");
    return 0;
}
