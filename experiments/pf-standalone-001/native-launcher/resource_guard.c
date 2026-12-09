#include "resource_guard.h"

static int valid(
    const pf_resource_guard *g,
    pf_runtime_resource resource)
{
    return g && g->ops &&
           g->ops->acquire && g->ops->release &&
           (unsigned)resource < PF_RUNTIME_RESOURCE_COUNT;
}

int pf_resource_ready(const pf_resource_guard *g)
{
    if (!g || !g->ops ||
        !g->ops->acquire || !g->ops->release)
        return 0;

    for (unsigned i = 0;
         i < PF_RUNTIME_RESOURCE_COUNT; ++i) {
        if (g->leases[i] != PF_LEASE_FREE)
            return 0;
    }

    return 1;
}

int pf_resource_acquire(
    pf_resource_guard *g,
    pf_runtime_resource resource)
{
    if (!valid(g, resource))
        return 0;

    for (unsigned i = 0;
         i < PF_RUNTIME_RESOURCE_COUNT; ++i) {
        if (g->leases[i] == PF_LEASE_UNCERTAIN)
            return 0;
    }

    if (g->leases[resource] != PF_LEASE_FREE)
        return 0;

    if (!g->ops->acquire(g->context, resource))
        return 0;

    g->leases[resource] = PF_LEASE_HELD;
    return 1;
}

int pf_resource_release(
    pf_resource_guard *g,
    pf_runtime_resource resource)
{
    if (!valid(g, resource))
        return 0;

    if (g->leases[resource] != PF_LEASE_HELD)
        return 0;

    g->leases[resource] = PF_LEASE_UNCERTAIN;

    if (!g->ops->release(g->context, resource))
        return 0;

    g->leases[resource] = PF_LEASE_FREE;
    return 1;
}
