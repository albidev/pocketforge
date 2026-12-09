#ifndef PF_NATIVE_RESOURCE_GUARD_H
#define PF_NATIVE_RESOURCE_GUARD_H

#include "pf_runtime.h"

typedef enum {
    PF_LEASE_FREE = 0,
    PF_LEASE_HELD,
    PF_LEASE_UNCERTAIN
} pf_lease_state;

typedef struct {
    int (*acquire)(void *, pf_runtime_resource);
    int (*release)(void *, pf_runtime_resource);
} pf_resource_ops;

typedef struct {
    const pf_resource_ops *ops;
    void *context;
    pf_lease_state leases[PF_RUNTIME_RESOURCE_COUNT];
} pf_resource_guard;

int pf_resource_ready(const pf_resource_guard *guard);

int pf_resource_acquire(
    pf_resource_guard *guard,
    pf_runtime_resource resource);

int pf_resource_release(
    pf_resource_guard *guard,
    pf_runtime_resource resource);

#endif
