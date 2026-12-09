#include "backend_input.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    volatile uint32_t words[2] = {0, 0};

    pf_native_input input = {0};
    pf_action action = PF_BACK;

    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_ERROR);

    puts("[PASS] Detached input rejected");

    input.ipc.words = words;

    const unsigned bits[] = {
        4, 6, 7, 5, 13, 14, 15, 10, 11
    };

    for (unsigned i = 0; i < PF_ACTION_COUNT; ++i) {
        words[0] = 0;

        assert(pf_native_input_poll(&input, &action)
               == PF_NATIVE_INPUT_IDLE);

        words[0] = UINT32_C(1) << bits[i];

        assert(pf_native_input_poll(&input, &action)
               == PF_NATIVE_INPUT_ACTION);

        assert(action == (pf_action)i);

        assert(pf_native_input_poll(&input, &action)
               == PF_NATIVE_INPUT_IDLE);
    }

    puts("[PASS] All 9 logical actions");
    puts("[PASS] Held buttons do not repeat");

    words[0] = 0;
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    words[0] = (1u << 4) | (1u << 6);
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    puts("[PASS] Ambiguous chord rejected");

    words[0] = 0;
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    words[0] = (1u << 16) | (1u << 13);
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    puts("[PASS] FN modifier suppresses navigation");

    words[0] = 0;
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    words[0] = (1u << 0) | (1u << 3);
    assert(pf_native_input_poll(&input, &action)
           == PF_NATIVE_INPUT_IDLE);

    puts("[PASS] SELECT+START reserved");

    /* Synthetic buffer is not an attached IPC segment. */
    input.ipc.words = NULL;

    assert(pf_native_input_close(&input) == 0);
    assert(pf_native_input_close(&input) == 0);

    puts("[PASS] Idempotent cleanup");

    return 0;
}
