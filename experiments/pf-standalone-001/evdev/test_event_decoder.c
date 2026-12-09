#include "event_decoder.h"
#include <assert.h>
#include <stdio.h>

static const pf_ev_binding bindings[] = {
    {100, 1u},
    {101, 2u},
    {102, 4u}
};

static pf_ev_result feed(
    pf_ev_decoder *d,
    uint16_t type,
    uint16_t code,
    int32_t value)
{
    return pf_ev_feed(d, bindings, 3,
                      type, code, value);
}

int main(void)
{
    pf_ev_decoder d = {0};

    assert(feed(&d, PF_EV_KEY, 100, 1) == PF_EV_IDLE);
    assert(d.pending == 1);
    assert(d.committed == 0);

    assert(feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0)
           == PF_EV_FRAME);
    assert(d.committed == 1);
    puts("[PASS] Atomic report commit");

    assert(feed(&d, PF_EV_KEY, 100, 0) == PF_EV_IDLE);
    assert(feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0)
           == PF_EV_FRAME);
    assert(d.committed == 0);
    puts("[PASS] Button release");

    feed(&d, PF_EV_KEY, 100, 1);
    feed(&d, PF_EV_KEY, 101, 1);
    assert(d.committed == 0);
    feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0);
    assert(d.committed == 3);
    puts("[PASS] Simultaneous buttons");

    for (unsigned i = 0; i < 120; ++i) {
        feed(&d, PF_EV_KEY, 100, 2);
        feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0);
        assert(d.committed == 3);
    }
    puts("[PASS] Autorepeat ignored");

    feed(&d, PF_EV_KEY, 999, 1);
    feed(&d, PF_EV_KEY, 102, -1);
    feed(&d, PF_EV_KEY, 102, 3);
    feed(&d, 99, 102, 1);
    feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0);
    assert(d.committed == 3);
    puts("[PASS] Unknown and invalid events ignored");

    feed(&d, PF_EV_KEY, 102, 1);
    assert(d.pending == 7);

    assert(feed(&d, PF_EV_SYN, PF_SYN_DROPPED, 0)
           == PF_EV_IDLE);
    assert(d.dropped == 1);

    feed(&d, PF_EV_KEY, 100, 0);
    feed(&d, PF_EV_KEY, 101, 0);

    assert(d.committed == 3);

    assert(feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0)
           == PF_EV_RESYNC);
    assert(d.dropped == 1);
    puts("[PASS] Dropped event isolation");

    pf_ev_resync(&d, 4);
    assert(d.pending == 4);
    assert(d.committed == 4);
    assert(d.dropped == 0);
    puts("[PASS] State resynchronization");

    feed(&d, PF_EV_KEY, 102, 0);
    feed(&d, PF_EV_SYN, PF_SYN_REPORT, 0);
    assert(d.committed == 0);
    puts("[PASS] Recovery after resynchronization");

    assert(pf_ev_feed(NULL, bindings, 3, 0, 0, 0)
           == PF_EV_ERROR);
    assert(pf_ev_feed(&d, NULL, 3, 0, 0, 0)
           == PF_EV_ERROR);
    puts("[PASS] Invalid argument handling");

    puts("[PASS] EV03 decoder regression 9/9");
    return 0;
}
