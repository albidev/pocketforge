#ifndef PF_CURRENT_LINUX_RUNTIME_H
#define PF_CURRENT_LINUX_RUNTIME_H

#include "native_runtime.h"
#include "backend_fbdev.h"
#include "linux_evdev.h"

/* A future platform owner must transfer and restore the resources using
 * these callbacks. Opening a device alone does not establish ownership.
 * No physical ownership provider is supplied by this slice. */
typedef struct {
    const pf_resource_ops *owner;
    void *owner_context;
    pf_fbdev *display;
    pf_linux_evdev *input;
    unsigned held;
    int uncertain;
} pf_current_linux;

extern const pf_native_runtime_ops pf_current_linux_ops;

#endif
