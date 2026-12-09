#ifndef PF_LINUX_EVDEV_H
#define PF_LINUX_EVDEV_H

#include "navigation.h"
#include "button_map.h"

typedef struct {
    int fd;
    unsigned count;
    pf_ev_binding bindings[PF_EV_MAX_BINDINGS];
    pf_ev_navigation navigation;
} pf_linux_evdev;

#define PF_LINUX_EVDEV_INIT { .fd = -1 }

int pf_linux_evdev_open(
    pf_linux_evdev *device,
    const char *path,
    const pf_ev_binding *bindings,
    unsigned count);

int pf_linux_evdev_close(
    pf_linux_evdev *device);

typedef enum {
    PF_EVDEV_ERROR = -1,
    PF_EVDEV_IDLE = 0,
    PF_EVDEV_ACTION = 1,
    PF_EVDEV_END = 2
} pf_evdev_result;

pf_evdev_result pf_linux_evdev_poll(
    pf_linux_evdev *device,
    int *action);

#endif
