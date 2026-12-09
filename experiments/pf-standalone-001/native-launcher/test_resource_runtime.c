#include "resource_guard.h"
#include <assert.h>
#include <stdio.h>

#define DISPLAY PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY)
#define INPUT PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT)

typedef struct {
    pf_resource_guard guard;
    unsigned held;
    unsigned fail_acquire;
    unsigned fail_release;
    unsigned release_order[3];
    unsigned releases;
    unsigned cancelled;
    unsigned cleaned;
    unsigned started;
    uint64_t now;
    pf_runtime_adapter_status outcome;
} fixture;

static int acquire(void *ctx, pf_runtime_resource r)
{
    fixture *f = ctx;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    if (f->fail_acquire & bit) return 0;
    assert(!(f->held & bit));
    f->held |= bit;
    return 1;
}

static int release(void *ctx, pf_runtime_resource r)
{
    fixture *f = ctx;
    unsigned bit = PF_RUNTIME_RES_BIT(r);
    assert(f->held & bit);
    assert(f->releases < 3);
    f->release_order[f->releases++] = r;
    if (f->fail_release & bit) return 0;
    f->held &= ~bit;
    return 1;
}

static const pf_resource_ops ops = {
    .acquire = acquire,
    .release = release
};

static pf_runtime_adapter_status prepare(void *ctx)
{
    fixture *f = ctx;
    return pf_resource_ready(&f->guard)
        ? PF_RUNTIME_ADAPTER_OK
        : PF_RUNTIME_ADAPTER_FAILED;
}

static pf_runtime_adapter_status start(void *ctx)
{
    fixture *f = ctx;
    assert(f->held == (DISPLAY | INPUT));
    ++f->started;
    return PF_RUNTIME_ADAPTER_OK;
}

static pf_runtime_adapter_status poll(void *ctx)
{
    fixture *f = ctx;
    return f->outcome;
}

static void cancel(void *ctx)
{
    fixture *f = ctx;
    ++f->cancelled;
}

static pf_runtime_adapter_status cleanup(void *ctx)
{
    fixture *f = ctx;
    ++f->cleaned;
    return pf_resource_ready(&f->guard)
        ? PF_RUNTIME_ADAPTER_OK
        : PF_RUNTIME_ADAPTER_FAILED;
}

static int guarded_acquire(void *ctx, pf_runtime_resource r)
{
    fixture *f = ctx;
    return pf_resource_acquire(&f->guard, r);
}

static int guarded_release(void *ctx, pf_runtime_resource r)
{
    fixture *f = ctx;
    return pf_resource_release(&f->guard, r);
}

static uint64_t clock_ms(void *ctx)
{
    return ((fixture *)ctx)->now;
}

static const pf_runtime_adapter adapter = {
    .prepare = prepare,
    .start = start,
    .poll = poll,
    .cancel = cancel,
    .cleanup = cleanup,
    .acquire = guarded_acquire,
    .release = guarded_release
};

static void init(fixture *f, pf_runtime *rt)
{
    *f = (fixture){0};
    f->guard.ops = &ops;
    f->guard.context = f;
    f->outcome = PF_RUNTIME_ADAPTER_EXITED;

    pf_runtime_init(rt, &adapter, f, clock_ms, f, 100);
}

static void launch(pf_runtime *rt)
{
    assert(pf_runtime_launch(rt, DISPLAY | INPUT)
           == PF_RUNTIME_OK);
}

static void terminal(pf_runtime *rt, fixture *f,
                     pf_runtime_result result)
{
    assert(rt->state == PF_RUNTIME_IDLE);
    assert(rt->launcher_restored);
    assert(!rt->foreground_owner);
    assert(!rt->held_resources);
    assert(rt->last_result == result);
    assert(f->cleaned == 1);
}

static void reverse_order(fixture *f)
{
    assert(f->releases == 2);
    assert(f->release_order[0] == PF_RUNTIME_RES_INPUT);
    assert(f->release_order[1] == PF_RUNTIME_RES_DISPLAY);
}

int main(void)
{
    fixture f;
    pf_runtime rt;

    init(&f, &rt);
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    terminal(&rt, &f, PF_RUNTIME_RESULT_EXITED);
    reverse_order(&f);
    assert(pf_resource_ready(&f.guard));
    assert(!f.held);
    puts("[PASS] Normal coordinator lifecycle");

    init(&f, &rt);
    f.fail_acquire = INPUT;
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_RESOURCE);
    terminal(&rt, &f, PF_RUNTIME_RESULT_FAILED);
    assert(f.releases == 1);
    assert(f.release_order[0] == PF_RUNTIME_RES_DISPLAY);
    assert(!f.started && !f.held);
    assert(pf_resource_ready(&f.guard));
    puts("[PASS] Partial acquisition rollback");

    init(&f, &rt);
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    assert(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
    terminal(&rt, &f, PF_RUNTIME_RESULT_CANCELLED);
    reverse_order(&f);
    assert(f.cancelled == 1);
    assert(pf_resource_ready(&f.guard));
    puts("[PASS] Cancellation releases all leases");

    init(&f, &rt);
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    f.now = 100;
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_TIMEOUT);
    terminal(&rt, &f, PF_RUNTIME_RESULT_TIMEOUT);
    reverse_order(&f);
    assert(f.cancelled == 1);
    assert(pf_resource_ready(&f.guard));
    puts("[PASS] Timeout releases all leases");

    init(&f, &rt);
    f.fail_release = DISPLAY;
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_RESOURCE);
    terminal(&rt, &f, PF_RUNTIME_RESULT_RELEASE_FAILED);
    reverse_order(&f);
    assert(!pf_resource_ready(&f.guard));
    assert(f.guard.leases[PF_RUNTIME_RES_DISPLAY]
           == PF_LEASE_UNCERTAIN);
    puts("[PASS] Restoration failure remains latched");

    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    assert(f.started == 1);
    assert(f.releases == 2);
    assert(!pf_resource_ready(&f.guard));
    puts("[PASS] Restart blocked after failed restoration");

    init(&f, &rt);
    f.fail_release = DISPLAY;
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    f.outcome = PF_RUNTIME_ADAPTER_CRASHED;
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    terminal(&rt, &f, PF_RUNTIME_RESULT_CRASHED);
    reverse_order(&f);
    assert(!pf_resource_ready(&f.guard));
    puts("[PASS] Crash preserves primary and restoration failures");

    init(&f, &rt);
    f.fail_release = DISPLAY;
    launch(&rt);
    assert(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    f.now = 100;
    assert(pf_runtime_step(&rt) == PF_RUNTIME_ERR_TIMEOUT);
    terminal(&rt, &f, PF_RUNTIME_RESULT_TIMEOUT);
    reverse_order(&f);
    assert(!pf_resource_ready(&f.guard));
    puts("[PASS] Timeout preserves primary and restoration failures");

    return 0;
}
