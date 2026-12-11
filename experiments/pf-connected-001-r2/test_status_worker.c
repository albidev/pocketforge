#define _POSIX_C_SOURCE 200809L
#include "status_worker.h"
#include <assert.h>
#include <stdio.h>
#include <stdatomic.h>
#include <time.h>

/* No device or network access: a controlled synthetic source with a gate
 * lets the owner exercise cancellation while the worker is in flight. */
typedef struct {
    atomic_int entered, release, mode, calls;
} fixture;
static void pause_ms(void){
    const struct timespec delay={0,1000000};
    nanosleep(&delay,0);
}
static void await_flag(atomic_int *flag){
    for(unsigned i=0;i<5000&&!atomic_load(flag);i++)pause_ms();
    assert(atomic_load(flag));
}
static int fake_sample(void *context,pf_poll_view view,pf_status_sample *s){
    fixture *f=context;
    assert(view>=PF_POLL_WIFI&&view<=PF_POLL_DETAILS);
    atomic_fetch_add(&f->calls,1);
    atomic_store(&f->entered,1);
    await_flag(&f->release);
    *s=(pf_status_sample){
        .net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP},
        .wifi={.ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,
               .dns=0xc0000201u,.rssi=60,.auth=1}
    };
    int mode=atomic_load(&f->mode);
    if(mode==1)return 0;
    if(mode==2)s->net.ip=PF_CONN_DOWN;
    if(mode==3)s->wifi.rssi=128;
    return 1;
}
static pf_status_work_result await_result(pf_status_worker *w){
    pf_status_work_result result={0};
    for(unsigned i=0;i<5000;i++){
        if(pf_status_worker_take(w,&result))return result;
        pause_ms();
    }
    assert(!"worker completion deadline");
    return result;
}
static void gate(fixture *f,int mode){
    atomic_store(&f->entered,0);
    atomic_store(&f->release,0);
    atomic_store(&f->mode,mode);
}
static void invalid_result(const pf_status_work_result *r){
    assert(r->sample.net.associated==PF_CONN_UNKNOWN&&
           r->sample.net.ip==PF_CONN_UNKNOWN&&r->sample.net.tailnet==PF_CONN_UNKNOWN);
    assert(!r->sample.wifi.ip&&!r->sample.wifi.gateway&&!r->sample.wifi.dns);
}
static void complete_ok(pf_status_worker *w,fixture *f,pf_poll_view view,uint64_t ticket){
    gate(f,0);
    assert(pf_status_worker_submit(w,view,ticket));
    await_flag(&f->entered);
    atomic_store(&f->release,1);
    pf_status_work_result r=await_result(w);
    assert(r.ticket==ticket&&r.view==view&&r.outcome==PF_STATUS_WORK_OK);
    assert(r.sample.net.tailnet==PF_CONN_UP);
    if(view==PF_POLL_DETAILS)assert(r.sample.wifi.ip==0xc0000202u);
    else assert(!r.sample.wifi.ip);
}
int main(void){
    pf_status_worker w={0};
    fixture f={0};
    atomic_init(&f.entered,0);atomic_init(&f.release,0);
    atomic_init(&f.mode,0);atomic_init(&f.calls,0);
    pf_status_work_result r={0};
    assert(!pf_status_worker_init(&w,0,&f));
    assert(!pf_status_worker_submit(&w,PF_POLL_WIFI,1));
    assert(pf_status_worker_init(&w,fake_sample,&f));
    assert(!pf_status_worker_submit(&w,PF_POLL_NONE,1));
    assert(!pf_status_worker_submit(&w,PF_POLL_WIFI,0));
    assert(!pf_status_worker_take(&w,&r));
    gate(&f,0);
    assert(pf_status_worker_submit(&w,PF_POLL_DETAILS,1));
    await_flag(&f.entered);
    assert(!pf_status_worker_take(&w,&r));
    assert(!pf_status_worker_submit(&w,PF_POLL_WIFI,2));
    pf_status_worker_cancel(&w);
    assert(!pf_status_worker_submit(&w,PF_POLL_WIFI,2));
    assert(!pf_status_worker_take(&w,&r));
    atomic_store(&f.release,1);
    r=await_result(&w);
    assert(r.ticket==1&&r.outcome==PF_STATUS_WORK_CANCELLED);
    invalid_result(&r);
    assert(!pf_status_worker_take(&w,&r));
    complete_ok(&w,&f,PF_POLL_WIFI,2);
    complete_ok(&w,&f,PF_POLL_TAILNET,3);
    complete_ok(&w,&f,PF_POLL_DETAILS,4);
    for(int mode=1;mode<=3;mode++){
        gate(&f,mode);
        assert(pf_status_worker_submit(&w,PF_POLL_DETAILS,(uint64_t)(4+mode)));
        await_flag(&f.entered);atomic_store(&f.release,1);
        r=await_result(&w);
        assert(r.outcome==PF_STATUS_WORK_FAILED&&r.ticket==(uint64_t)(4+mode));
        invalid_result(&r);
    }

    /* Integrate the prior pure policy: leave a view while a sample is running.
     * A late successful source result must not become a fresh UI sample. */
    pf_status_poll p;
    pf_status_poll_init(&p);
    pf_status_poll_context(&p,PF_POLL_WIFI,1,1,1,100);
    uint64_t ticket=pf_status_poll_request(&p,1);assert(ticket);
    gate(&f,0);
    assert(pf_status_worker_submit(&w,PF_POLL_WIFI,ticket));
    await_flag(&f.entered);
    pf_status_poll_context(&p,PF_POLL_NONE,1,1,1,200);
    atomic_store(&f.release,1);
    r=await_result(&w);
    assert(r.outcome==PF_STATUS_WORK_OK);
    assert(!pf_status_poll_complete(&p,r.ticket,1,300));
    assert(!pf_status_poll_fresh(&p)&&!p.pending);

    /* Repeated lifecycle and join: source gate is open before destroy.
     * No assumption that a blocked source can be forcibly interrupted. */
    for(unsigned i=0;i<12;i++){
        gate(&f,0);
        assert(pf_status_worker_submit(&w,PF_POLL_DETAILS,100+i));
        await_flag(&f.entered);
        atomic_store(&f.release,1);
        pf_status_worker_destroy(&w);
        assert(!w.initialized&&!pf_status_worker_take(&w,&r));
        pf_status_worker_destroy(&w);
        assert(pf_status_worker_init(&w,fake_sample,&f));
    }
    pf_status_worker_destroy(&w);
    assert(atomic_load(&f.calls)==20);
    puts("PASS status-only synthetic worker: single slot, cancel, validation, late results, 12 join/reinit cycles");
    return 0;
}
