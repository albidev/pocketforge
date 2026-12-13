#ifndef PF_CURRENT_OWNER_H
#define PF_CURRENT_OWNER_H

#include "resource_guard.h"

/* A platform provider must distinguish clean failure from uncertain
 * ownership. No default provider or hardware admission is implied. */
typedef enum {
    PF_HANDOFF_DENIED = 0,
    PF_HANDOFF_OK = 1,
    PF_HANDOFF_UNCERTAIN = 2
} pf_handoff_result;

typedef struct {
    pf_handoff_result (*claim)(void *, pf_runtime_resource);
    pf_handoff_result (*attach)(void *, pf_runtime_resource);
    pf_handoff_result (*detach)(void *, pf_runtime_resource);
    pf_handoff_result (*restore)(void *, pf_runtime_resource);
} pf_handoff_ops;

typedef struct {
    const pf_handoff_ops *ops;
    void *context;
    unsigned held;
    unsigned uncertain;
} pf_current_owner;

/* Zero-initialize once per independent ownership session. Do not clear
 * uncertainty to retry; recovery is a platform responsibility. */
extern const pf_resource_ops pf_current_owner_ops;

#endif
