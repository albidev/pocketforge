#include "runtime_input.h"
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

pf_native_event pf_ev_runtime_poll(
    void *context,
    pf_action *action)
{
    if (!context || !action) {
        errno = EINVAL;
        return PF_NATIVE_EVENT_ERROR;
    }

    int next = -1;

    pf_evdev_result result =
        pf_linux_evdev_poll(context, &next);

    switch (result) {
    case PF_EVDEV_IDLE:
        return PF_NATIVE_EVENT_IDLE;

    case PF_EVDEV_END:
        return PF_NATIVE_EVENT_END;

    case PF_EVDEV_ACTION:
        if (next < 0 ||
            (unsigned)next >= PF_ACTION_COUNT) {
            errno = EINVAL;
            return PF_NATIVE_EVENT_ERROR;
        }

        *action = (pf_action)next;
        return PF_NATIVE_EVENT_ACTION;

    case PF_EVDEV_ERROR:
    default:
        return PF_NATIVE_EVENT_ERROR;
    }
}
