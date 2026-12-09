#include "resource_guard.h"
#include <assert.h>
#include <stdio.h>

typedef struct {
    unsigned held;
    unsigned fail_acquire;
    unsigned fail_release;
    unsigned acquisitions;
    unsigned releases;
} fixture;

static int acquire(void *context, pf_runtime_resource r)
{
    fixture *f = context;
    unsigned bit = PF_RUNTIME_RES_BIT(r);

    ++f->acquisitions;

    if (f->fail_acquire & bit)
        return 0;

    assert(!(f->held & bit));
    f->held |= bit;
    return 1;
}

static int release(void *context, pf_runtime_resource r)
{
    fixture *f = context;
    unsigned bit = PF_RUNTIME_RES_BIT(r);

    ++f->releases;

    assert(f->held & bit);

    if (f->fail_release & bit)
        return 0;

    f->held &= ~bit;
    return 1;
}

int main(void)
{
    fixture f = {0};

    const pf_resource_ops ops = {
        .acquire = acquire,
        .release = release
    };

    pf_resource_guard g = {
        .ops = &ops,
        .context = &f
    };

    assert(pf_resource_ready(&g));

    assert(pf_resource_acquire(&g, PF_RUNTIME_RES_DISPLAY));
    assert(!pf_resource_ready(&g));

    assert(!pf_resource_acquire(&g, PF_RUNTIME_RES_DISPLAY));
    assert(f.acquisitions == 1);

    assert(pf_resource_release(&g, PF_RUNTIME_RES_DISPLAY));
    assert(pf_resource_ready(&g));
    assert(!f.held);

    puts("[PASS] Normal lease lifecycle");
    puts("[PASS] Duplicate acquisition rejected");

    assert(!pf_resource_release(&g, PF_RUNTIME_RES_DISPLAY));
    assert(f.releases == 1);

    puts("[PASS] Duplicate release rejected");

    f.fail_acquire = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT);

    assert(!pf_resource_acquire(&g, PF_RUNTIME_RES_INPUT));
    assert(pf_resource_ready(&g));

    puts("[PASS] Acquisition failure preserves free state");

    assert(pf_resource_acquire(&g, PF_RUNTIME_RES_DISPLAY));

    f.fail_release = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY);

    assert(!pf_resource_release(&g, PF_RUNTIME_RES_DISPLAY));
    assert(g.leases[PF_RUNTIME_RES_DISPLAY] == PF_LEASE_UNCERTAIN);
    assert(!pf_resource_ready(&g));

    puts("[PASS] Failed release latches uncertain state");

    unsigned before = f.acquisitions;

    assert(!pf_resource_acquire(&g, PF_RUNTIME_RES_DISPLAY));
    assert(!pf_resource_acquire(&g, PF_RUNTIME_RES_INPUT));
    assert(!pf_resource_acquire(&g, PF_RUNTIME_RES_AUDIO));
    assert(f.acquisitions == before);

    puts("[PASS] Uncertain state blocks all acquisitions");

    before = f.releases;

    assert(!pf_resource_release(&g, PF_RUNTIME_RES_DISPLAY));
    assert(f.releases == before);

    puts("[PASS] Failed release is not repeated");

    return 0;
}
