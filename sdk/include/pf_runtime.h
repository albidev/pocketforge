#ifndef PF_RUNTIME_H
#define PF_RUNTIME_H
#include <stdint.h>

/* Deterministic foreground coordinator. Contract: docs/contracts/RUNTIME.md.
 * Adapter callbacks are synchronous and must not retain the coordinator pointer.
 * Enum values are explicit but not yet ABI-stable; see RUNTIME.md. */
typedef enum {
    PF_RUNTIME_IDLE=0, PF_RUNTIME_PREPARING=1, PF_RUNTIME_ACQUIRING=2,
    PF_RUNTIME_STARTING=3, PF_RUNTIME_RUNNING=4, PF_RUNTIME_RELEASING=5,
    PF_RUNTIME_RESTORING=6
} pf_runtime_state;

typedef enum {
    PF_RUNTIME_RES_DISPLAY=0, PF_RUNTIME_RES_INPUT=1, PF_RUNTIME_RES_AUDIO=2,
    PF_RUNTIME_RESOURCE_COUNT=3
} pf_runtime_resource;
#define PF_RUNTIME_RES_BIT(resource) (1u << (unsigned)(resource))
#define PF_RUNTIME_RES_ALL ((1u << PF_RUNTIME_RESOURCE_COUNT)-1u)

typedef enum {
    PF_RUNTIME_ADAPTER_OK=0, PF_RUNTIME_ADAPTER_RUNNING=1,
    PF_RUNTIME_ADAPTER_EXITED=2, PF_RUNTIME_ADAPTER_EXIT_NONZERO=3,
    PF_RUNTIME_ADAPTER_CRASHED=4, PF_RUNTIME_ADAPTER_FAILED=5
} pf_runtime_adapter_status;
typedef enum {
    PF_RUNTIME_OK=0, PF_RUNTIME_ERR_ARGUMENT=1, PF_RUNTIME_ERR_BUSY=2,
    PF_RUNTIME_ERR_ADAPTER=3, PF_RUNTIME_ERR_RESOURCE=4, PF_RUNTIME_ERR_TIMEOUT=5,
    PF_RUNTIME_ERR_CANCELLED=6, PF_RUNTIME_ERR_REENTRANT=7
} pf_runtime_status;
typedef enum {
    PF_RUNTIME_RESULT_NONE=0, PF_RUNTIME_RESULT_EXITED=1,
    PF_RUNTIME_RESULT_FAILED=2, PF_RUNTIME_RESULT_CRASHED=3,
    PF_RUNTIME_RESULT_TIMEOUT=4, PF_RUNTIME_RESULT_CANCELLED=5,
    PF_RUNTIME_RESULT_RELEASE_FAILED=6
} pf_runtime_result;

/* Callback return domains (see RUNTIME.md): prepare/start/cleanup accept only
 * PF_RUNTIME_ADAPTER_OK; poll accepts RUNNING or a terminal outcome (OK and
 * FAILED are invalid there). Unknown statuses fail as adapter errors. acquire
 * treats any nonzero as success; release treats nonzero as success. A failed
 * start releases acquired leases and runs cleanup; only successful start makes
 * cancellation eligible. Missing callbacks reject launch with ERR_ARGUMENT. */
typedef struct {
    pf_runtime_adapter_status (*prepare)(void *context);
    pf_runtime_adapter_status (*start)(void *context);
    pf_runtime_adapter_status (*poll)(void *context);
    void (*cancel)(void *context);
    pf_runtime_adapter_status (*cleanup)(void *context);
    /* acquire: nonzero means ownership transferred. release: nonzero means the
     * release attempt succeeded; each successful acquire receives one attempt. */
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
    int in_callback;
    uint64_t deadline_ms;
} pf_runtime;

void pf_runtime_init(pf_runtime *runtime, const pf_runtime_adapter *adapter,
                     void *adapter_context, pf_runtime_clock clock,
                     void *clock_context, uint64_t timeout_ms);
/* Which app runs is decided by the adapter (via its context); the coordinator
 * only orders the lifecycle and leases, so launch takes no app identity. */
pf_runtime_status pf_runtime_launch(pf_runtime *runtime, unsigned resources);
/* Drives prepare/acquire/start and subsequent polls. A terminal result always
 * releases leases, cleans the adapter, and marks the launcher restored. */
pf_runtime_status pf_runtime_step(pf_runtime *runtime);
/* Cancellation is synchronous; repeated cancellation while idle is rejected. */
pf_runtime_status pf_runtime_cancel(pf_runtime *runtime);
#endif
