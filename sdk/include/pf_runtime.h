#ifndef PF_RUNTIME_H
#define PF_RUNTIME_H
#include <stdint.h>

/* Deterministic foreground coordinator. Contract: docs/contracts/RUNTIME.md.
 * Adapter callbacks are synchronous and must not retain the coordinator pointer. */
typedef enum {
    PF_RUNTIME_IDLE=0, PF_RUNTIME_PREPARING, PF_RUNTIME_ACQUIRING,
    PF_RUNTIME_STARTING, PF_RUNTIME_RUNNING, PF_RUNTIME_RELEASING,
    PF_RUNTIME_RESTORING
} pf_runtime_state;

typedef enum {
    PF_RUNTIME_RES_DISPLAY=0, PF_RUNTIME_RES_INPUT, PF_RUNTIME_RES_AUDIO,
    PF_RUNTIME_RESOURCE_COUNT
} pf_runtime_resource;
#define PF_RUNTIME_RES_BIT(resource) (1u << (unsigned)(resource))
#define PF_RUNTIME_RES_ALL ((1u << PF_RUNTIME_RESOURCE_COUNT)-1u)

typedef enum {
    PF_RUNTIME_ADAPTER_OK=0, PF_RUNTIME_ADAPTER_RUNNING,
    PF_RUNTIME_ADAPTER_EXITED, PF_RUNTIME_ADAPTER_EXIT_NONZERO,
    PF_RUNTIME_ADAPTER_CRASHED, PF_RUNTIME_ADAPTER_FAILED
} pf_runtime_adapter_status;
typedef enum {
    PF_RUNTIME_OK=0, PF_RUNTIME_ERR_ARGUMENT, PF_RUNTIME_ERR_BUSY,
    PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_ERR_RESOURCE, PF_RUNTIME_ERR_TIMEOUT,
    PF_RUNTIME_ERR_CANCELLED
} pf_runtime_status;
typedef enum {
    PF_RUNTIME_RESULT_NONE=0, PF_RUNTIME_RESULT_EXITED,
    PF_RUNTIME_RESULT_FAILED, PF_RUNTIME_RESULT_CRASHED,
    PF_RUNTIME_RESULT_TIMEOUT, PF_RUNTIME_RESULT_CANCELLED,
    PF_RUNTIME_RESULT_RELEASE_FAILED
} pf_runtime_result;

typedef struct {
    pf_runtime_adapter_status (*prepare)(void *context);
    pf_runtime_adapter_status (*start)(void *context);
    pf_runtime_adapter_status (*poll)(void *context);
    void (*cancel)(void *context);
    pf_runtime_adapter_status (*cleanup)(void *context);
    /* acquire returns nonzero only if ownership was acquired. release is called
     * at most once for each successful acquire, even when it reports failure. */
    int (*acquire)(void *context, pf_runtime_resource resource);
    int (*release)(void *context, pf_runtime_resource resource);
} pf_runtime_adapter;
typedef uint64_t (*pf_runtime_clock)(void *context);

typedef struct {
    const pf_runtime_adapter *adapter;
    void *adapter_context;
    pf_runtime_clock clock;
    void *clock_context;
    uint64_t timeout_ms; /* zero disables timeout */
    uint64_t started_ms;
    unsigned requested_resources;
    unsigned held_resources;
    pf_runtime_state state;
    pf_runtime_result last_result;
    int foreground_owner;
    int launcher_restored;
    int adapter_prepared;
    int adapter_started;
    int adapter_cleaned;
} pf_runtime;

void pf_runtime_init(pf_runtime *runtime, const pf_runtime_adapter *adapter,
                     void *adapter_context, pf_runtime_clock clock,
                     void *clock_context, uint64_t timeout_ms);
pf_runtime_status pf_runtime_launch(pf_runtime *runtime, const char *identity,
                                     unsigned resources);
/* Drives prepare/acquire/start and subsequent polls. A terminal result always
 * releases leases, cleans the adapter, and marks the launcher restored. */
pf_runtime_status pf_runtime_step(pf_runtime *runtime);
/* Cancellation is synchronous; repeated cancellation while idle is rejected. */
pf_runtime_status pf_runtime_cancel(pf_runtime *runtime);
#endif
