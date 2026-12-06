#include "pf_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } assertions++; } while (0)

typedef enum { EV_PREPARE,EV_ACQUIRE,EV_START,EV_POLL_RUNNING,EV_POLL_EXITED,EV_POLL_NONZERO,EV_POLL_CRASH,EV_POLL_INVALID,EV_CANCEL,EV_RELEASE,EV_CLEANUP,EV_COUNT } event;
static unsigned transition_coverage[8][EV_COUNT];
static unsigned assertions;
static int lifecycle_bad;
typedef struct {
    uint64_t now;
    pf_runtime_adapter_status prepare, start, poll;
    int acquire_fail, release_fail, cancel_count, cleanup_count, cleanup_fail, poll_after_release;
    int prepared, started, acquired[PF_RUNTIME_RESOURCE_COUNT], released[PF_RUNTIME_RESOURCE_COUNT];
    int acq_order[32], rel_order[32];
    int acq_n, rel_n, polls; pf_runtime *runtime, *observed; pf_runtime_status reentrant_status, reentrant_launch_status, reentrant_step_status;
} fake;
static void trace(fake *f,event e,pf_runtime_state state) {
    if (!f->observed || f->observed->state!=state || !f->observed->foreground_owner || f->observed->launcher_restored) lifecycle_bad=1;
    if ((unsigned)state<8u) transition_coverage[state][e]++;
}
static uint64_t clock_now(void *ctx) { return ((fake *)ctx)->now; }
static pf_runtime_adapter_status prepare(void *ctx) { fake *f=ctx; trace(f,EV_PREPARE,PF_RUNTIME_PREPARING); f->prepared++; return f->prepare; }
static pf_runtime_adapter_status start(void *ctx) { fake *f=ctx; trace(f,EV_START,PF_RUNTIME_STARTING); f->started++; return f->start; }
static pf_runtime_adapter_status poll(void *ctx) { fake *f=ctx; event e=EV_POLL_INVALID; if(f->poll==PF_RUNTIME_ADAPTER_RUNNING)e=EV_POLL_RUNNING; else if(f->poll==PF_RUNTIME_ADAPTER_EXITED)e=EV_POLL_EXITED; else if(f->poll==PF_RUNTIME_ADAPTER_EXIT_NONZERO)e=EV_POLL_NONZERO; else if(f->poll==PF_RUNTIME_ADAPTER_CRASHED)e=EV_POLL_CRASH; trace(f,e,PF_RUNTIME_RUNNING); f->polls++; for(unsigned i=0;i<PF_RUNTIME_RESOURCE_COUNT;i++) if(f->released[i]) f->poll_after_release++; return f->poll; }
static void cancel(void *ctx) { fake *f=ctx; trace(f,EV_CANCEL,PF_RUNTIME_RUNNING); f->cancel_count++; }
static pf_runtime_adapter_status cleanup(void *ctx) { fake *f=ctx; trace(f,EV_CLEANUP,PF_RUNTIME_RELEASING); f->cleanup_count++; return f->cleanup_fail?PF_RUNTIME_ADAPTER_FAILED:PF_RUNTIME_ADAPTER_OK; }
static int acquire(void *ctx, pf_runtime_resource r) { fake *f=ctx; trace(f,EV_ACQUIRE,PF_RUNTIME_ACQUIRING); int ok=f->acquire_fail!=(int)r+1; if(ok) { f->acquired[r]++; f->acq_order[f->acq_n++]=r; } if(f->runtime) { f->reentrant_status=pf_runtime_cancel(f->runtime); f->reentrant_launch_status=pf_runtime_launch(f->runtime,"nested",0); f->reentrant_step_status=pf_runtime_step(f->runtime); } return ok; }
static int release(void *ctx, pf_runtime_resource r) { fake *f=ctx; trace(f,EV_RELEASE,PF_RUNTIME_RELEASING); f->released[r]++; f->rel_order[f->rel_n++]=r; return f->release_fail!=(int)r+1; }
static const pf_runtime_adapter adapter={prepare,start,poll,cancel,cleanup,acquire,release};
static void setup(pf_runtime *rt, fake *f, uint64_t timeout) {
    memset(f,0,sizeof *f); f->prepare=f->start=PF_RUNTIME_ADAPTER_OK; f->poll=PF_RUNTIME_ADAPTER_RUNNING;
    f->observed=rt;
    pf_runtime_init(rt,&adapter,f,clock_now,f,timeout);
}
static int invariant(const pf_runtime *rt, const fake *f) {
    for (unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) {
        if (f->acquired[r]>1 || f->released[r]>f->acquired[r]) return 0;
    }
    if (rt->state<PF_RUNTIME_IDLE || rt->state>PF_RUNTIME_RESTORING) return 0;
    if (rt->foreground_owner && rt->state!=PF_RUNTIME_PREPARING && rt->state!=PF_RUNTIME_ACQUIRING
        && rt->state!=PF_RUNTIME_RUNNING && rt->state!=PF_RUNTIME_STARTING) return 0;
    if (rt->state==PF_RUNTIME_IDLE && (rt->foreground_owner || !rt->launcher_restored)) return 0;
    if (rt->state!=PF_RUNTIME_IDLE && (!rt->foreground_owner || rt->launcher_restored)) return 0;
    unsigned observed=0;
    for (unsigned i=0;i<PF_RUNTIME_RESOURCE_COUNT;i++) if (f->acquired[i]>f->released[i]) observed|=PF_RUNTIME_RES_BIT(i);
    if (rt->held_resources!=observed) return 0;
    return 1;
}
static int launch_run(pf_runtime *rt) {
    CHECK(pf_runtime_launch(rt,"test.game",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
    CHECK(rt->foreground_owner && !rt->launcher_restored && rt->state==PF_RUNTIME_PREPARING);
    CHECK(pf_runtime_step(rt)==PF_RUNTIME_OK); /* prepare, lease, start */
    CHECK(rt->state==PF_RUNTIME_RUNNING && rt->foreground_owner && !rt->launcher_restored);
    CHECK(rt->held_resources==PF_RUNTIME_RES_ALL);
    return 0;
}
static int finish_and_check(pf_runtime *rt, fake *f, pf_runtime_result want) {
    CHECK(rt->state==PF_RUNTIME_IDLE);
    CHECK(rt->last_result==want);
    CHECK(rt->launcher_restored);
    CHECK(!rt->foreground_owner);
    for(unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) CHECK(f->acquired[r]==f->released[r]);
    CHECK(rt->requested_resources==0 && rt->held_resources==0);
    CHECK(rt->foreground_owner==0 && rt->launcher_restored==1);
    CHECK(f->rel_n==f->acq_n);
    for(int i=1;i<f->acq_n;i++) CHECK(f->acq_order[i-1]<f->acq_order[i]);
    for(int i=0;i<f->rel_n;i++) CHECK(f->rel_order[i]==f->acq_order[f->acq_n-1-i]);
    CHECK(f->cleanup_count==1);
    CHECK(f->poll_after_release==0);
    CHECK(invariant(rt,f));
    return 0;
}
static int scenario_success(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_EXITED);
}
static int scenario_nonzero(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    f.poll=PF_RUNTIME_ADAPTER_EXIT_NONZERO; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_FAILED);
}
static int scenario_start_failure(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); f.start=PF_RUNTIME_ADAPTER_FAILED;
    CHECK(pf_runtime_launch(&rt,"test.game",7)==PF_RUNTIME_OK); CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_FAILED);
}
static int scenario_prepare_failure(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); f.prepare=PF_RUNTIME_ADAPTER_FAILED;
    CHECK(pf_runtime_launch(&rt,"test.game",7)==PF_RUNTIME_OK); CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_FAILED);
}
static int scenario_acquire_failure(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); f.acquire_fail=3;
    CHECK(pf_runtime_launch(&rt,"test.game",7)==PF_RUNTIME_OK); CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_RESOURCE);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_FAILED);
}
static int scenario_crash(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    f.poll=PF_RUNTIME_ADAPTER_CRASHED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_CRASHED);
}
static int scenario_timeout(void) {
    pf_runtime rt; fake f; setup(&rt,&f,10); CHECK(launch_run(&rt)==0);
    f.now=10; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_TIMEOUT);
    CHECK(f.cancel_count==1); return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_TIMEOUT);
}
static int scenario_cancel(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED); CHECK(f.cancel_count==1);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_CANCELLED);
}
static int scenario_release_failure(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    f.poll=PF_RUNTIME_ADAPTER_EXITED; f.release_fail=2;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_RESOURCE);
    CHECK(f.released[PF_RUNTIME_RES_AUDIO]==1);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_RELEASE_FAILED);
}
static int scenario_rejected_while_active(void) {
    pf_runtime rt; fake f; setup(&rt,&f,100); CHECK(launch_run(&rt)==0);
    CHECK(pf_runtime_launch(&rt,"other",7)==PF_RUNTIME_ERR_BUSY);
    f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    return finish_and_check(&rt,&f,PF_RUNTIME_RESULT_EXITED);
}
static int scenario_argument_guards(void) {
    pf_runtime rt; fake f; setup(&rt,&f,0);
    pf_runtime_init(NULL,&adapter,&f,clock_now,&f,0);
    CHECK(pf_runtime_launch(NULL,"x",0)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_launch(&rt,NULL,0)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_launch(&rt,"",0)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_launch(&rt,"x",PF_RUNTIME_RES_ALL+1u)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_step(NULL)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_cancel(NULL)==PF_RUNTIME_ERR_ARGUMENT);
    return 0;
}
static int scenario_primary_failure_preserved(void) {
    pf_runtime rt; fake f; setup(&rt,&f,0); CHECK(launch_run(&rt)==0);
    f.release_fail=1; f.poll=PF_RUNTIME_ADAPTER_CRASHED;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER);
    CHECK(rt.last_result==PF_RUNTIME_RESULT_CRASHED && rt.launcher_restored);
    CHECK(f.rel_n==3 && f.cleanup_count==1);
    return 0;
}
static int scenario_cancel_before_start(void) {
    pf_runtime rt; fake f; setup(&rt,&f,0);
    CHECK(pf_runtime_launch(&rt,"cancel early",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
    CHECK(rt.foreground_owner && !rt.launcher_restored);
    CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED);
    CHECK(rt.state==PF_RUNTIME_IDLE && rt.last_result==PF_RUNTIME_RESULT_CANCELLED);
    CHECK(!rt.foreground_owner && rt.launcher_restored && rt.held_resources==0);
    CHECK(f.prepared==0 && f.started==0 && f.cancel_count==0 && f.cleanup_count==0);
    return 0;
}
static int scenario_masks_and_failures(void) {
    for(unsigned mask=0;mask<=PF_RUNTIME_RES_ALL;mask++) {
        pf_runtime rt; fake f; setup(&rt,&f,0);
        CHECK(pf_runtime_launch(&rt,"mask",mask)==PF_RUNTIME_OK);
        CHECK(rt.foreground_owner && !rt.launcher_restored);
        CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
        CHECK(rt.held_resources==mask);
        for(unsigned i=0;i<PF_RUNTIME_RESOURCE_COUNT;i++) CHECK(!!f.acquired[i]==!!(mask&PF_RUNTIME_RES_BIT(i)));
        f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
        CHECK(rt.state==PF_RUNTIME_IDLE && rt.launcher_restored && !rt.foreground_owner);
        CHECK(f.acq_n==f.rel_n);
        for(int i=0;i<f.rel_n;i++) CHECK(f.rel_order[i]==f.acq_order[f.acq_n-1-i]);
    }
    for(int failed=1;failed<=PF_RUNTIME_RESOURCE_COUNT;failed++) {
        pf_runtime rt; fake f; setup(&rt,&f,0); f.acquire_fail=failed;
        CHECK(pf_runtime_launch(&rt,"failure",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
        CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_RESOURCE);
        CHECK(rt.state==PF_RUNTIME_IDLE && rt.launcher_restored && !rt.foreground_owner);
        CHECK(f.acq_n==failed-1 && f.rel_n==f.acq_n);
        CHECK(f.cleanup_count==1);
        for(int i=0;i<f.rel_n;i++) CHECK(f.rel_order[i]==f.acq_order[f.acq_n-1-i]);
    }
    return 0;
}
static int scenario_cleanup_failure_and_reuse(void) {
    pf_runtime rt; fake f; setup(&rt,&f,0); f.cleanup_fail=1;
    CHECK(pf_runtime_launch(&rt,"cleanup",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    f.poll=PF_RUNTIME_ADAPTER_EXITED;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_RESOURCE);
    CHECK(rt.last_result==PF_RUNTIME_RESULT_RELEASE_FAILED && f.cleanup_count==1);
    f.cleanup_fail=0; f.poll=PF_RUNTIME_ADAPTER_RUNNING;
    CHECK(pf_runtime_launch(&rt,"reuse",PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT))==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK && rt.held_resources==PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT));
    f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    CHECK(f.cleanup_count==2 && rt.launcher_restored && !rt.foreground_owner);
    return 0;
}
static int scenario_invalid_and_null(void) {
    pf_runtime rt; fake f; setup(&rt,&f,10);
    CHECK(pf_runtime_launch(&rt,"bad",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
    const pf_runtime_adapter incomplete={0};
    pf_runtime_init(&rt,NULL,&f,clock_now,&f,1);
    CHECK(pf_runtime_launch(&rt,"null adapter",0)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_ARGUMENT);
    const pf_runtime_adapter *valid=&adapter;
    for(unsigned missing=0;missing<7;missing++) {
        pf_runtime_adapter candidate=*valid;
        switch(missing) { case 0:candidate.prepare=NULL;break; case 1:candidate.start=NULL;break;
            case 2:candidate.poll=NULL;break; case 3:candidate.cancel=NULL;break; case 4:candidate.cleanup=NULL;break;
            case 5:candidate.acquire=NULL;break; default:candidate.release=NULL;break; }
        pf_runtime_init(&rt,&candidate,&f,clock_now,&f,1);
        CHECK(pf_runtime_launch(&rt,"missing callback",0)==PF_RUNTIME_ERR_ARGUMENT);
    }
    pf_runtime_init(&rt,&incomplete,&f,clock_now,&f,1);
    CHECK(pf_runtime_launch(&rt,"bad",0)==PF_RUNTIME_ERR_ARGUMENT);
    pf_runtime_init(&rt,&adapter,&f,NULL,&f,1);
    CHECK(pf_runtime_launch(&rt,"bad",0)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_step(NULL)==PF_RUNTIME_ERR_ARGUMENT);
    CHECK(pf_runtime_cancel(NULL)==PF_RUNTIME_ERR_ARGUMENT);
    setup(&rt,&f,0); f.prepare=(pf_runtime_adapter_status)99;
    CHECK(pf_runtime_launch(&rt,"unknown prepare",0)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER && rt.state==PF_RUNTIME_IDLE);
    setup(&rt,&f,0); f.start=(pf_runtime_adapter_status)99;
    CHECK(pf_runtime_launch(&rt,"unknown start",0)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER && rt.state==PF_RUNTIME_IDLE);
    setup(&rt,&f,0); CHECK(launch_run(&rt)==0); f.poll=(pf_runtime_adapter_status)99;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER && rt.last_result==PF_RUNTIME_RESULT_FAILED);
    setup(&rt,&f,0); f.cleanup_fail=1;
    CHECK(pf_runtime_launch(&rt,"unknown cleanup",0)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK); f.poll=PF_RUNTIME_ADAPTER_EXITED;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_RESOURCE);
    return 0;
}
static int scenario_reentrant(void) {
    pf_runtime rt; fake f; setup(&rt,&f,0); f.runtime=&rt;
    CHECK(pf_runtime_launch(&rt,"reentrant",PF_RUNTIME_RES_ALL)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    CHECK(f.reentrant_status==PF_RUNTIME_ERR_REENTRANT);
    CHECK(f.reentrant_launch_status==PF_RUNTIME_ERR_REENTRANT);
    CHECK(f.reentrant_step_status==PF_RUNTIME_ERR_REENTRANT);
    CHECK(rt.state==PF_RUNTIME_RUNNING && rt.foreground_owner && rt.held_resources==PF_RUNTIME_RES_ALL);
    f.runtime=NULL; f.poll=PF_RUNTIME_ADAPTER_EXITED;
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK);
    CHECK(rt.state==PF_RUNTIME_IDLE && rt.launcher_restored && !rt.foreground_owner);
    return 0;
}
static int scenario_deadline_edges(void) {
    pf_runtime rt; fake f; setup(&rt,&f,5); f.now=17;
    CHECK(pf_runtime_launch(&rt,"nonzero clock",0)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK && rt.started_ms==17 && rt.deadline_ms==22);
    f.now=21; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK && rt.state==PF_RUNTIME_RUNNING);
    f.now=22; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_TIMEOUT && rt.last_result==PF_RUNTIME_RESULT_TIMEOUT);
    setup(&rt,&f,10); f.now=UINT64_MAX-3;
    CHECK(pf_runtime_launch(&rt,"saturated",0)==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK && rt.deadline_ms==UINT64_MAX);
    f.now=UINT64_MAX-1; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK && rt.state==PF_RUNTIME_RUNNING);
    f.now=UINT64_MAX; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_TIMEOUT);
    return 0;
}
static int run_scenarios(void) {
    int (*cases[])(void)={scenario_success,scenario_nonzero,scenario_start_failure,scenario_prepare_failure,
        scenario_acquire_failure,scenario_crash,scenario_timeout,scenario_cancel,scenario_release_failure,scenario_rejected_while_active,
        scenario_masks_and_failures,scenario_cleanup_failure_and_reuse,scenario_invalid_and_null,scenario_reentrant,scenario_deadline_edges,scenario_cancel_before_start,scenario_argument_guards,scenario_primary_failure_preserved};
    const char *names[]={"success","nonzero exit","start failure","prepare failure","acquire failure","crash","timeout","cancel","release failure","second launch","resource masks","cleanup and reuse","invalid callbacks","reentrant callback","deadline edges","cancel before start","argument guards","preserve primary failure"};
    for(size_t i=0;i<sizeof cases/sizeof cases[0];i++){ if(cases[i]()) {fprintf(stderr,"scenario %s failed\n",names[i]);return 1;} }
    return 0;
}
static int randomized(void) {
    uint32_t seed=0x10c0ffeeu; unsigned transitions=0, continues=0, relaunches=0;
    for(unsigned round=0;round<300;round++) {
        pf_runtime rt; fake f; setup(&rt,&f,20);
        unsigned cycles=1u+((round>>2)%3u);
        for(unsigned cycle=0;cycle<cycles;cycle++) {
            seed=seed*1664525u+1013904223u;
            unsigned resources=(seed>>24)&PF_RUNTIME_RES_ALL;
            CHECK(pf_runtime_launch(&rt,"random",resources)==PF_RUNTIME_OK);
            CHECK(rt.foreground_owner && !rt.launcher_restored);
            CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK); transitions++;
            CHECK(rt.state==PF_RUNTIME_RUNNING && rt.held_resources==resources);
            for(unsigned step=0;step<12 && rt.state!=PF_RUNTIME_IDLE;step++) {
                seed=seed*1664525u+1013904223u;
                unsigned choice=(seed>>27)&7u;
                if(choice<4u) { f.poll=PF_RUNTIME_ADAPTER_RUNNING; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK); continues++; }
                else if(choice==4u) { CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED); transitions++; }
                else if(choice==5u) { f.poll=PF_RUNTIME_ADAPTER_CRASHED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER); transitions++; }
                else if(choice==6u) { f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK); transitions++; }
                else { f.now=20; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_TIMEOUT); transitions++; }
                CHECK(invariant(&rt,&f));
                if(rt.state==PF_RUNTIME_RUNNING) CHECK(pf_runtime_launch(&rt,"intruder",resources)==PF_RUNTIME_ERR_BUSY);
            }
            if(rt.state!=PF_RUNTIME_IDLE) { CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED); transitions++; CHECK(invariant(&rt,&f)); }
            CHECK(rt.launcher_restored && !rt.foreground_owner && f.cleanup_count==1);
            for(unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) CHECK(f.acquired[r]==f.released[r]);
            if(cycle+1<cycles) { relaunches++; f.now=0; f.cleanup_count=0; memset(f.acquired,0,sizeof f.acquired); memset(f.released,0,sizeof f.released); f.acq_n=f.rel_n=0; }
        }
    }
    CHECK(continues>300 && relaunches>100 && transitions>300);
    printf("runtime-coverage: transitions=%u continuing-polls=%u relaunches=%u\n",transitions,continues,relaunches);
    return 0;
}
static int check_transition_coverage(void) {
    const struct { unsigned state; event event; } required[]={
        {PF_RUNTIME_PREPARING,EV_PREPARE},{PF_RUNTIME_ACQUIRING,EV_ACQUIRE},
        {PF_RUNTIME_STARTING,EV_START},{PF_RUNTIME_RUNNING,EV_POLL_RUNNING},
        {PF_RUNTIME_RUNNING,EV_POLL_EXITED},{PF_RUNTIME_RUNNING,EV_POLL_NONZERO},
        {PF_RUNTIME_RUNNING,EV_POLL_CRASH},{PF_RUNTIME_RUNNING,EV_POLL_INVALID},
        {PF_RUNTIME_RUNNING,EV_CANCEL},{PF_RUNTIME_RELEASING,EV_RELEASE},
        {PF_RUNTIME_RELEASING,EV_CLEANUP}};
    for(size_t i=0;i<sizeof required/sizeof required[0];i++) CHECK(transition_coverage[required[i].state][required[i].event]>0);
    CHECK(!lifecycle_bad);
    printf("runtime-coverage: lifecycle state/event=%zu/%zu reachable pairs\n",sizeof required/sizeof required[0],sizeof required/sizeof required[0]);
    return 0;
}
int main(int argc,char **argv) {
    (void)argv; if(argc>2){fprintf(stderr,"usage: runtime-test [fixture-dir]\n");return 2;}
    if(run_scenarios()||randomized()||check_transition_coverage()) return 1;
    printf("runtime-test: 0 failures, %u assertions, 18 scenarios, 300 seeded sequences\n",assertions);
    return 0;
}
