#ifndef PF_NATIVE_RUNTIME_H
#define PF_NATIVE_RUNTIME_H

#include "launcher_app.h"
#include "resource_guard.h"

typedef enum {
    PF_NATIVE_EVENT_ERROR = -1,
    PF_NATIVE_EVENT_IDLE = 0,
    PF_NATIVE_EVENT_ACTION = 1,
    PF_NATIVE_EVENT_END = 2
} pf_native_event;

typedef struct {
    pf_resource_ops resources;

    pf_native_event (*poll)(
        void *, pf_action *);

    int (*present)(
        void *, const pf_surface *);
} pf_native_runtime_ops;

typedef struct {
    pf_resource_guard guard;
    const pf_native_runtime_ops *ops;
    void *context;

    pf_native_launcher *launcher;
    pf_surface *surface;
    const char *catalog_path;

    pf_app_runner runner;

    int opened;
    int cancelled;
    unsigned frames;
} pf_native_runtime;

extern const pf_runtime_adapter
    pf_native_runtime_adapter;

#endif
