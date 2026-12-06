#include "pf_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } assertions++; } while (0)

static unsigned assertions;
typedef struct {
    uint64_t now;
    pf_runtime_adapter_status prepare, start, poll;
    int acquire_fail, release_fail, cancel_count, cleanup_count, poll_after_release;
    int prepared, started, acquired[PF_RUNTIME_RESOURCE_COUNT], released[PF_RUNTIME_RESOURCE_COUNT];
} fake;
static uint64_t clock_now(void *ctx) { return ((fake *)ctx)->now; }
static pf_runtime_adapter_status prepare(void *ctx) { fake *f=ctx; f->prepared++; return f->prepare; }
static pf_runtime_adapter_status start(void *ctx) { fake *f=ctx; f->started++; return f->start; }
static pf_runtime_adapter_status poll(void *ctx) { fake *f=ctx; for(unsigned i=0;i<PF_RUNTIME_RESOURCE_COUNT;i++) if(f->released[i]) f->poll_after_release++; return f->poll; }
static void cancel(void *ctx) { ((fake *)ctx)->cancel_count++; }
static pf_runtime_adapter_status cleanup(void *ctx) { ((fake *)ctx)->cleanup_count++; return PF_RUNTIME_ADAPTER_OK; }
static int acquire(void *ctx, pf_runtime_resource r) { fake *f=ctx; int ok=f->acquire_fail!=(int)r+1; if(ok) f->acquired[r]++; return ok; }
static int release(void *ctx, pf_runtime_resource r) { fake *f=ctx; f->released[r]++; return f->release_fail!=(int)r+1; }
static const pf_runtime_adapter adapter={prepare,start,poll,cancel,cleanup,acquire,release};
static void setup(pf_runtime *rt, fake *f, uint64_t timeout) {
    memset(f,0,sizeof *f); f->prepare=f->start=PF_RUNTIME_ADAPTER_OK; f->poll=PF_RUNTIME_ADAPTER_RUNNING;
    pf_runtime_init(rt,&adapter,f,clock_now,f,timeout);
}
static int invariant(const pf_runtime *rt, const fake *f) {
    unsigned owners=0;
    for (unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) {
        if (f->acquired[r]>1 || f->released[r]>f->acquired[r]) return 0;
        if (f->acquired[r]!=f->released[r]) owners++;
    }
    if (owners>PF_RUNTIME_RESOURCE_COUNT) return 0;
    if (rt->state<PF_RUNTIME_IDLE || rt->state>PF_RUNTIME_RESTORING) return 0;
    if (rt->foreground_owner && rt->state!=PF_RUNTIME_PREPARING && rt->state!=PF_RUNTIME_ACQUIRING
        && rt->state!=PF_RUNTIME_RUNNING && rt->state!=PF_RUNTIME_STARTING) return 0;
    if (rt->state==PF_RUNTIME_IDLE && (rt->foreground_owner || owners)) return 0;
    return 1;
}
static int launch_run(pf_runtime *rt) {
    CHECK(pf_runtime_launch(rt,"test.game",PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY)|PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT)|PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_AUDIO))==PF_RUNTIME_OK);
    CHECK(pf_runtime_step(rt)==PF_RUNTIME_OK); /* prepare, lease, start */
    CHECK(rt->state==PF_RUNTIME_RUNNING);
    return 0;
}
static int finish_and_check(pf_runtime *rt, fake *f, pf_runtime_result want) {
    CHECK(rt->state==PF_RUNTIME_IDLE);
    CHECK(rt->last_result==want);
    CHECK(rt->launcher_restored);
    CHECK(!rt->foreground_owner);
    for(unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) CHECK(f->acquired[r]==f->released[r]);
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
static int run_scenarios(void) {
    int (*cases[])(void)={scenario_success,scenario_nonzero,scenario_start_failure,scenario_prepare_failure,
        scenario_acquire_failure,scenario_crash,scenario_timeout,scenario_cancel,scenario_release_failure,scenario_rejected_while_active};
    const char *names[]={"success","nonzero exit","start failure","prepare failure","acquire failure","crash","timeout","cancel","release failure","second launch"};
    for(size_t i=0;i<sizeof cases/sizeof cases[0];i++){ if(cases[i]()) {fprintf(stderr,"scenario %s failed\n",names[i]);return 1;} }
    return 0;
}
static int randomized(void) {
    uint32_t seed=0x10c0ffeeu;
    for(unsigned round=0;round<300;round++) {
        pf_runtime rt; fake f; setup(&rt,&f,20); CHECK(pf_runtime_launch(&rt,"random",7)==PF_RUNTIME_OK);
        for(unsigned step=0;step<12 && rt.state!=PF_RUNTIME_IDLE;step++) {
            seed=seed*1664525u+1013904223u;
            if(rt.state==PF_RUNTIME_RUNNING) {
                switch((seed>>28)&3u) {
                    case 0: CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED); break;
                    case 1: f.poll=PF_RUNTIME_ADAPTER_CRASHED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_ADAPTER); break;
                    case 2: f.poll=PF_RUNTIME_ADAPTER_EXITED; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK); break;
                    default: f.now=20; CHECK(pf_runtime_step(&rt)==PF_RUNTIME_ERR_TIMEOUT); break;
                }
            } else CHECK(pf_runtime_step(&rt)==PF_RUNTIME_OK || rt.state==PF_RUNTIME_IDLE);
            CHECK(invariant(&rt,&f));
            if(rt.state==PF_RUNTIME_RUNNING) CHECK(pf_runtime_launch(&rt,"intruder",7)==PF_RUNTIME_ERR_BUSY);
        }
        if(rt.state!=PF_RUNTIME_IDLE) { CHECK(pf_runtime_cancel(&rt)==PF_RUNTIME_ERR_CANCELLED); CHECK(invariant(&rt,&f)); }
        CHECK(rt.launcher_restored); CHECK(!rt.foreground_owner); CHECK(f.cleanup_count==1); CHECK(f.poll_after_release==0);
        for(unsigned r=0;r<PF_RUNTIME_RESOURCE_COUNT;r++) CHECK(f.acquired[r]==f.released[r]);
    }
    return 0;
}
int main(int argc,char **argv) {
    (void)argv; if(argc>2){fprintf(stderr,"usage: runtime-test [fixture-dir]\n");return 2;}
    if(run_scenarios()||randomized()) return 1;
    printf("runtime-test: 0 failures, %u assertions, 10 scenarios, 300 seeded sequences\n",assertions);
    return 0;
}
