#include "current_owner.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    pf_handoff_result result[4][2];
    unsigned log[16];
    unsigned count;
} fake;

static pf_handoff_result call(fake *f, unsigned step, pf_runtime_resource r)
{
    assert(f->count < 16 && (unsigned)r < 2);
    f->log[f->count++] = step * 2 + (unsigned)r;
    return f->result[step][r];
}
static pf_handoff_result claim(void *p, pf_runtime_resource r) { return call(p, 0, r); }
static pf_handoff_result attach(void *p, pf_runtime_resource r) { return call(p, 1, r); }
static pf_handoff_result detach(void *p, pf_runtime_resource r) { return call(p, 2, r); }
static pf_handoff_result restore(void *p, pf_runtime_resource r) { return call(p, 3, r); }
static const pf_handoff_ops ops = {claim, attach, detach, restore};

static fake fresh(void)
{
    fake f = {0};
    for (unsigned s = 0; s < 4; ++s)
        for (unsigned r = 0; r < 2; ++r)
            f.result[s][r] = PF_HANDOFF_OK;
    return f;
}

static void expect(fake *f, const unsigned *log, unsigned count)
{
    assert(f->count == count);
    assert(!memcmp(f->log, log, count * sizeof(*log)));
}

int main(void)
{
    const pf_resource_ops *api = &pf_current_owner_ops;
    fake f = fresh();
    pf_current_owner o = {.ops = &ops, .context = &f};
    assert(!api->acquire(NULL, PF_RUNTIME_RES_DISPLAY));
    assert(!api->acquire(&o, PF_RUNTIME_RES_AUDIO));
    assert(!api->release(&o, PF_RUNTIME_RES_DISPLAY));
    assert(f.count == 0);

    assert(api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
    assert(!api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
    assert(api->acquire(&o, PF_RUNTIME_RES_INPUT));
    assert(api->release(&o, PF_RUNTIME_RES_INPUT));
    assert(api->release(&o, PF_RUNTIME_RES_DISPLAY));
    assert(!o.held && !o.uncertain);
    expect(&f, (unsigned[]){0,2,1,3,5,7,4,6}, 8);

    f = fresh();
    f.result[0][0] = PF_HANDOFF_DENIED;
    assert(!api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
    expect(&f, (unsigned[]){0}, 1);
    assert(!o.held && !o.uncertain);

    f = fresh();
    f.result[1][0] = PF_HANDOFF_DENIED;
    assert(!api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
    expect(&f, (unsigned[]){0,2,6}, 3);
    assert(!o.held && !o.uncertain);

    /* Each failure starts a separate synthetic session. */
    for (unsigned scenario = 0; scenario < 5; ++scenario) {
        f = fresh();
        o = (pf_current_owner){.ops = &ops, .context = &f};
        if (scenario == 0)
            f.result[0][1] = PF_HANDOFF_UNCERTAIN;
        if (scenario == 1)
            f.result[1][1] = PF_HANDOFF_UNCERTAIN;
        if (scenario == 2) {
            f.result[1][1] = PF_HANDOFF_DENIED;
            f.result[3][1] = PF_HANDOFF_DENIED;
        }
        if (scenario == 3)
            f.result[2][1] = PF_HANDOFF_UNCERTAIN;
        if (scenario == 4)
            f.result[3][1] = PF_HANDOFF_DENIED;

        assert(api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
        if (scenario < 3)
            assert(!api->acquire(&o, PF_RUNTIME_RES_INPUT));
        else {
            assert(api->acquire(&o, PF_RUNTIME_RES_INPUT));
            assert(!api->release(&o, PF_RUNTIME_RES_INPUT));
        }
        assert(o.uncertain == PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT));
        unsigned n = f.count;
        assert(!api->acquire(&o, PF_RUNTIME_RES_INPUT));
        assert(!api->release(&o, PF_RUNTIME_RES_INPUT));
        assert(f.count == n);
        assert(api->release(&o, PF_RUNTIME_RES_DISPLAY));
        assert(!o.held && o.uncertain);
        assert(!api->acquire(&o, PF_RUNTIME_RES_DISPLAY));
        if (scenario == 0) expect(&f, (unsigned[]){0,2,1,4,6}, 5);
        if (scenario == 1) expect(&f, (unsigned[]){0,2,1,3,4,6}, 6);
        if (scenario == 2) expect(&f, (unsigned[]){0,2,1,3,7,4,6}, 7);
        if (scenario == 3) expect(&f, (unsigned[]){0,2,1,3,5,4,6}, 7);
        if (scenario == 4) expect(&f, (unsigned[]){0,2,1,3,5,7,4,6}, 8);
    }

    puts("[PASS] Ownership transaction: normal, denial, rollback, uncertainty");
    return 0;
}
