#define _POSIX_C_SOURCE 200809L
#include "status_controller.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

typedef struct {atomic_int calls,entered,release,fail;} fixture;
static void pause_ms(void){
    const struct timespec delay={0,1000000};nanosleep(&delay,0);
}
static void wait_entered(fixture *f){
    for(unsigned i=0;i<5000&&!atomic_load(&f->entered);i++)pause_ms();
    assert(atomic_load(&f->entered));
}
static void prepare(fixture *f,int fail){
    atomic_store(&f->entered,0);atomic_store(&f->release,0);atomic_store(&f->fail,fail);
}
static int source(void *context,pf_poll_view view,pf_status_sample *s){
    fixture *f=context;
    atomic_fetch_add(&f->calls,1);atomic_store(&f->entered,1);
    for(unsigned i=0;i<5000&&!atomic_load(&f->release);i++)pause_ms();
    if(!atomic_load(&f->release)||atomic_load(&f->fail))return 0;
    *s=(pf_status_sample){.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP},
         .wifi={.ip=0xc0000202u,.mask=0xffffff00u,.rssi=60,.auth=1}};
    assert(view>=PF_POLL_WIFI&&view<=PF_POLL_DETAILS);return 1;
}
static void tick(pf_status_controller *c,pf_status_worker *w,pf_poll_view view,
                 int gate,int awake,int board,int manual,uint64_t now){
    pf_status_controller_step(c,w,view,gate,awake,board,manual,now);
}
static void drain(pf_status_controller *c,pf_status_worker *w,pf_poll_view view,
                  int gate,int awake,int board,uint64_t now){
    for(unsigned i=0;i<5000&&c->policy.pending;i++){
        tick(c,w,view,gate,awake,board,0,now);pause_ms();
    }
    assert(!c->policy.pending);
}
int main(void){
    pf_status_controller c;
    pf_status_worker w={0};
    fixture f={0};
    atomic_init(&f.calls,0);atomic_init(&f.entered,0);atomic_init(&f.release,0);atomic_init(&f.fail,0);
    pf_status_controller_init(&c);
    assert(pf_status_worker_init(&w,source,&f));
    pf_connected_menu m={0};m.usb_discovery_only=1;m.page=9;
    m.usb.net_result=PF_NET_VALID;m.usb.wifi_detail.ip=0xc0000203u;
    tick(&c,&w,PF_POLL_DETAILS,0,1,1,1,100);
    tick(&c,&w,PF_POLL_DETAILS,0,1,1,0,10000);
    assert(!c.policy.pending&&!atomic_load(&f.calls));
    assert(!pf_status_controller_apply(&c,&m)&&m.usb.wifi_detail.ip==0xc0000203u);

    /* Gate opens on the same view: no automatic rearm, explicit A only. */
    tick(&c,&w,PF_POLL_DETAILS,1,1,1,0,11000);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.policy.pending);
    prepare(&f,0);tick(&c,&w,PF_POLL_DETAILS,1,1,1,1,11001);
    wait_entered(&f);
    assert(c.ui.phase==PF_STATUS_UI_REFRESHING&&pf_status_controller_apply(&c,&m));
    assert(m.usb.net_result!=PF_NET_VALID&&!m.usb.wifi_detail.ip);
    tick(&c,&w,PF_POLL_DETAILS,1,1,1,1,11002);
    assert(atomic_load(&f.calls)==1);
    atomic_store(&f.release,1);drain(&c,&w,PF_POLL_DETAILS,1,1,1,11100);
    assert(c.ui.phase==PF_STATUS_UI_LIVE&&c.ui.sample_age_s==0);
    assert(pf_status_controller_apply(&c,&m)&&m.usb.wifi_detail.ip==0xc0000202u);
    assert(m.usb.candidate==PF_USB_UNKNOWN);
    m.page=7;assert(!pf_status_controller_apply(&c,&m));m.page=9;
    tick(&c,&w,PF_POLL_DETAILS,1,1,1,0,13100);
    assert(c.ui.phase==PF_STATUS_UI_LIVE&&c.ui.sample_age_s==2);
    tick(&c,&w,PF_POLL_DETAILS,1,1,1,0,16099);
    assert(!c.policy.pending);
    prepare(&f,0);tick(&c,&w,PF_POLL_DETAILS,1,1,1,0,16100);
    wait_entered(&f);assert(c.policy.pending&&atomic_load(&f.calls)==2);
    tick(&c,&w,PF_POLL_DETAILS,1,1,1,0,26100);
    assert(c.ui.phase==PF_STATUS_UI_STALE&&!c.snapshot.wifi_detail.ip);
    /* Switch pages in flight; no cross-view result or concurrent request. */
    tick(&c,&w,PF_POLL_TAILNET,1,1,1,1,26101);
    assert(c.policy.pending&&c.ui.phase==PF_STATUS_UI_WAITING);
    atomic_store(&f.release,1);drain(&c,&w,PF_POLL_TAILNET,1,1,1,26200);
    assert(c.ui.phase==PF_STATUS_UI_WAITING&&c.snapshot.net_result!=PF_NET_VALID);
    prepare(&f,1);tick(&c,&w,PF_POLL_TAILNET,1,1,1,1,26201);
    wait_entered(&f);atomic_store(&f.release,1);
    drain(&c,&w,PF_POLL_TAILNET,1,1,1,26300);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.snapshot.wifi_detail.ip);
    tick(&c,&w,PF_POLL_TAILNET,1,1,1,0,40000);
    assert(!c.policy.pending&&atomic_load(&f.calls)==3);

    prepare(&f,0);tick(&c,&w,PF_POLL_TAILNET,1,1,1,1,40001);
    wait_entered(&f);
    tick(&c,&w,PF_POLL_TAILNET,0,1,1,0,40002);
    assert(!c.active&&c.ui.phase==PF_STATUS_UI_MANUAL);
    m.page=8;m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,1};
    m.usb.net_result=PF_NET_VALID;
    assert(pf_status_controller_apply(&c,&m)&&m.status_ui.phase==PF_STATUS_UI_MANUAL);
    assert(m.usb.net_result==PF_NET_NOT_TESTED);
    atomic_store(&f.release,1);drain(&c,&w,PF_POLL_TAILNET,0,1,1,40100);
    tick(&c,&w,PF_POLL_TAILNET,1,1,1,0,50000);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.policy.pending);

    prepare(&f,0);tick(&c,&w,PF_POLL_TAILNET,1,1,1,1,50001);
    wait_entered(&f);
    tick(&c,&w,PF_POLL_TAILNET,1,0,0,0,50002);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.snapshot.wifi_detail.ip);
    atomic_store(&f.release,1);drain(&c,&w,PF_POLL_TAILNET,1,0,0,50100);
    tick(&c,&w,PF_POLL_TAILNET,1,1,1,0,60000);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.policy.pending);
    pf_status_worker_destroy(&w);
    pf_status_controller_init(&c);
    tick(&c,&w,PF_POLL_WIFI,1,1,1,1,70000);
    assert(c.ui.phase==PF_STATUS_UI_PAUSED&&!c.policy.pending);
    assert(atomic_load(&f.calls)==5);
    puts("PASS integrated status controller: gate, manual fallback, cadence, freshness, cancellation, failure, view binding and resume");
    return 0;
}
