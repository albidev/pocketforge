#ifndef PF_EV_RUNTIME_INPUT_H
#define PF_EV_RUNTIME_INPUT_H

#include "linux_evdev.h"
#include "native_runtime.h"

pf_native_event pf_ev_runtime_poll(
    void *context,
    pf_action *action);

#endif
