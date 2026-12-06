#include "pf_runtime.h"
#include <string.h>

static int adapter_valid(const pf_runtime_adapter *a) {
    return a && a->prepare && a->start && a->poll && a->cancel && a->cleanup
        && a->acquire && a->release;
}
static pf_runtime_adapter_status call_status(pf_runtime *r,
        pf_runtime_adapter_status (*fn)(void *)) {
    r->in_callback=1;
    pf_runtime_adapter_status result=fn(r->adapter_context);
    r->in_callback=0;
    return result;
}
static void call_void(pf_runtime *r, void (*fn)(void *)) {
    r->in_callback=1; fn(r->adapter_context); r->in_callback=0;
}
static int call_resource(pf_runtime *r, int (*fn)(void *,pf_runtime_resource),
                         pf_runtime_resource resource) {
    r->in_callback=1; int result=fn(r->adapter_context,resource); r->in_callback=0;
    return result;
}
static uint64_t call_clock(pf_runtime *r) {
    r->in_callback=1; uint64_t result=r->clock(r->clock_context); r->in_callback=0;
    return result;
}
void pf_runtime_init(pf_runtime *r, const pf_runtime_adapter *a, void *ac,
                     pf_runtime_clock clock, void *cc, uint64_t timeout_ms) {
    if (!r) return;
    memset(r,0,sizeof *r);
    r->adapter=a; r->adapter_context=ac; r->clock=clock; r->clock_context=cc;
    r->timeout_ms=timeout_ms; r->state=PF_RUNTIME_IDLE; r->launcher_restored=1;
}
static pf_runtime_status complete(pf_runtime *r, pf_runtime_result result,
                                  pf_runtime_status status) {
    int release_failed=0;
    r->state=PF_RUNTIME_RELEASING;
    for (int i=(int)PF_RUNTIME_RESOURCE_COUNT-1;i>=0;i--) {
        unsigned bit=PF_RUNTIME_RES_BIT(i);
        if (r->held_resources&bit) {
            r->held_resources&=~bit;
            if (!call_resource(r,r->adapter->release,(pf_runtime_resource)i))
                release_failed=1;
        }
    }
    if (r->adapter_prepared&&!r->adapter_cleaned) {
        r->adapter_cleaned=1;
        if (call_status(r,r->adapter->cleanup)!=PF_RUNTIME_ADAPTER_OK)
            release_failed=1;
    }
    r->state=PF_RUNTIME_RESTORING;
    r->foreground_owner=0;
    r->launcher_restored=1;
    if (release_failed&&result==PF_RUNTIME_RESULT_EXITED) {
        result=PF_RUNTIME_RESULT_RELEASE_FAILED; status=PF_RUNTIME_ERR_RESOURCE;
    }
    r->last_result=result;
    r->requested_resources=0;
    r->state=PF_RUNTIME_IDLE;
    return status;
}
pf_runtime_status pf_runtime_launch(pf_runtime *r,const char *identity,unsigned resources) {
    if (!r) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->in_callback) return PF_RUNTIME_ERR_REENTRANT;
    if (!identity||!*identity||!adapter_valid(r->adapter)||!r->clock
        ||(resources&~PF_RUNTIME_RES_ALL)) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->state!=PF_RUNTIME_IDLE||!r->launcher_restored) return PF_RUNTIME_ERR_BUSY;
    r->requested_resources=resources; r->held_resources=0;
    r->last_result=PF_RUNTIME_RESULT_NONE; r->adapter_prepared=0;
    r->adapter_started=0; r->adapter_cleaned=0; r->deadline_ms=0;
    r->foreground_owner=1; r->launcher_restored=0; r->state=PF_RUNTIME_PREPARING;
    return PF_RUNTIME_OK;
}
pf_runtime_status pf_runtime_step(pf_runtime *r) {
    if (!r) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->in_callback) return PF_RUNTIME_ERR_REENTRANT;
    if (!adapter_valid(r->adapter)||!r->clock) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->state==PF_RUNTIME_IDLE) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->state==PF_RUNTIME_PREPARING) {
        r->adapter_prepared=1;
        if (call_status(r,r->adapter->prepare)!=PF_RUNTIME_ADAPTER_OK)
            return complete(r,PF_RUNTIME_RESULT_FAILED,PF_RUNTIME_ERR_ADAPTER);
        r->state=PF_RUNTIME_ACQUIRING;
        for (unsigned i=0;i<PF_RUNTIME_RESOURCE_COUNT;i++) {
            unsigned bit=PF_RUNTIME_RES_BIT(i);
            if ((r->requested_resources&bit)&&!call_resource(r,r->adapter->acquire,(pf_runtime_resource)i))
                return complete(r,PF_RUNTIME_RESULT_FAILED,PF_RUNTIME_ERR_RESOURCE);
            if (r->requested_resources&bit) r->held_resources|=bit;
        }
        r->state=PF_RUNTIME_STARTING;
        if (call_status(r,r->adapter->start)!=PF_RUNTIME_ADAPTER_OK)
            return complete(r,PF_RUNTIME_RESULT_FAILED,PF_RUNTIME_ERR_ADAPTER);
        r->adapter_started=1; r->started_ms=call_clock(r);
        if (r->timeout_ms) {
            r->deadline_ms=UINT64_MAX-r->started_ms<r->timeout_ms
                ? UINT64_MAX : r->started_ms+r->timeout_ms;
        }
        r->state=PF_RUNTIME_RUNNING;
        return PF_RUNTIME_OK;
    }
    if (r->state!=PF_RUNTIME_RUNNING) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->timeout_ms && call_clock(r)>=r->deadline_ms) {
        call_void(r,r->adapter->cancel);
        return complete(r,PF_RUNTIME_RESULT_TIMEOUT,PF_RUNTIME_ERR_TIMEOUT);
    }
    switch (call_status(r,r->adapter->poll)) {
    case PF_RUNTIME_ADAPTER_RUNNING: return PF_RUNTIME_OK;
    case PF_RUNTIME_ADAPTER_EXITED: return complete(r,PF_RUNTIME_RESULT_EXITED,PF_RUNTIME_OK);
    case PF_RUNTIME_ADAPTER_EXIT_NONZERO: return complete(r,PF_RUNTIME_RESULT_FAILED,PF_RUNTIME_OK);
    case PF_RUNTIME_ADAPTER_CRASHED: return complete(r,PF_RUNTIME_RESULT_CRASHED,PF_RUNTIME_ERR_ADAPTER);
    default: return complete(r,PF_RUNTIME_RESULT_FAILED,PF_RUNTIME_ERR_ADAPTER);
    }
}
pf_runtime_status pf_runtime_cancel(pf_runtime *r) {
    if (!r) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->in_callback) return PF_RUNTIME_ERR_REENTRANT;
    if (!adapter_valid(r->adapter)) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->state==PF_RUNTIME_IDLE) return PF_RUNTIME_ERR_ARGUMENT;
    if (r->adapter_started) call_void(r,r->adapter->cancel);
    return complete(r,PF_RUNTIME_RESULT_CANCELLED,PF_RUNTIME_ERR_CANCELLED);
}
