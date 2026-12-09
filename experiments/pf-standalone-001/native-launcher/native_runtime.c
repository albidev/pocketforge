#include "native_runtime.h"

static pf_runtime_adapter_status prepare(void *ctx)
{
    pf_native_runtime *n = ctx;

    if (!n->ops || !n->ops->poll ||
        !n->ops->present ||
        !n->launcher || !n->surface ||
        !pf_resource_ready(&n->guard))
        return PF_RUNTIME_ADAPTER_FAILED;

    n->cancelled = 0;
    n->frames = 0;

    if (pf_native_launcher_open(
            n->launcher, n->catalog_path))
        return PF_RUNTIME_ADAPTER_FAILED;

    n->opened = 1;

    n->runner = (pf_app_runner){
        .app = &pf_native_launcher_app,
        .state = n->launcher,
        .surface = n->surface,
        .phase = PF_APP_NEW
    };

    return PF_RUNTIME_ADAPTER_OK;
}

static int render(
    pf_native_runtime *n,
    const pf_action *action)
{
    if (n->guard.leases[PF_RUNTIME_RES_DISPLAY]
        != PF_LEASE_HELD)
        return 0;

    if (pf_app_frame(&n->runner, action)
        != PF_APP_FRAME_DRAWN)
        return 0;

    if (n->ops->present(n->context, n->surface))
        return 0;

    ++n->frames;
    return 1;
}

static pf_runtime_adapter_status start(void *ctx)
{
    pf_native_runtime *n = ctx;

    if (n->guard.leases[PF_RUNTIME_RES_INPUT]
        != PF_LEASE_HELD)
        return PF_RUNTIME_ADAPTER_FAILED;

    return render(n, NULL)
        ? PF_RUNTIME_ADAPTER_OK
        : PF_RUNTIME_ADAPTER_FAILED;
}

static pf_runtime_adapter_status poll(void *ctx)
{
    pf_native_runtime *n = ctx;
    pf_action action;

    if (n->cancelled)
        return PF_RUNTIME_ADAPTER_EXITED;

    if (n->guard.leases[PF_RUNTIME_RES_INPUT]
        != PF_LEASE_HELD)
        return PF_RUNTIME_ADAPTER_FAILED;

    switch (n->ops->poll(n->context, &action)) {
    case PF_NATIVE_EVENT_IDLE:
        return PF_RUNTIME_ADAPTER_RUNNING;

    case PF_NATIVE_EVENT_END:
        return PF_RUNTIME_ADAPTER_EXITED;

    case PF_NATIVE_EVENT_ACTION:
        return render(n, &action)
            ? PF_RUNTIME_ADAPTER_RUNNING
            : PF_RUNTIME_ADAPTER_FAILED;

    default:
        return PF_RUNTIME_ADAPTER_FAILED;
    }
}

static void cancel(void *ctx)
{
    pf_native_runtime *n = ctx;
    n->cancelled = 1;
}

static pf_runtime_adapter_status cleanup(void *ctx)
{
    pf_native_runtime *n = ctx;

    n->runner.phase = PF_APP_STOPPED;

    if (n->opened) {
        pf_native_launcher_close(n->launcher);
        n->opened = 0;
    }

    return pf_resource_ready(&n->guard)
        ? PF_RUNTIME_ADAPTER_OK
        : PF_RUNTIME_ADAPTER_FAILED;
}

static int acquire(void *ctx, pf_runtime_resource r)
{
    pf_native_runtime *n = ctx;
    return pf_resource_acquire(&n->guard, r);
}

static int release(void *ctx, pf_runtime_resource r)
{
    pf_native_runtime *n = ctx;
    return pf_resource_release(&n->guard, r);
}

const pf_runtime_adapter pf_native_runtime_adapter = {
    .prepare = prepare,
    .start = start,
    .poll = poll,
    .cancel = cancel,
    .cleanup = cleanup,
    .acquire = acquire,
    .release = release
};
