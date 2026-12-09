#include "backend_input.h"
#include <errno.h>

_Static_assert(
    PF_UP == 0 && PF_DOWN == 1 &&
    PF_LEFT == 2 && PF_RIGHT == 3 &&
    PF_ACCEPT == 4 && PF_BACK == 5 &&
    PF_SEARCH == 6 &&
    PF_PAGE_PREV == 7 &&
    PF_PAGE_NEXT == 8 &&
    PF_ACTION_COUNT == 9,
    "SDK action order changed"
);

int pf_native_input_open(
    pf_native_input *input,
    const char *path)
{
    if (!input) {
        errno = EINVAL;
        return -1;
    }

    if (!pf_input_attach(&input->ipc, path))
        return -1;

    input->nav = (struct pf_nav){0};

    return 0;
}

pf_native_input_result pf_native_input_poll(
    pf_native_input *input,
    pf_action *action)
{
    if (!input || !action) {
        errno = EINVAL;
        return PF_NATIVE_INPUT_ERROR;
    }

    struct pf_input_sample sample;

    if (!pf_input_sample(&input->ipc, &sample))
        return PF_NATIVE_INPUT_ERROR;

    int result = pf_nav_step(
        &input->nav, true, sample.word0, 0);

    if (result == PF_NAV_NONE)
        return PF_NATIVE_INPUT_IDLE;

    if (result < 0 ||
        (unsigned)result >= PF_ACTION_COUNT) {
        errno = EINVAL;
        return PF_NATIVE_INPUT_ERROR;
    }

    *action = (pf_action)result;

    return PF_NATIVE_INPUT_ACTION;
}

int pf_native_input_close(pf_native_input *input)
{
    if (!input) {
        errno = EINVAL;
        return -1;
    }

    if (!pf_input_detach(&input->ipc))
        return -1;

    input->nav = (struct pf_nav){0};

    return 0;
}
