#ifndef PF_STATUS_SESSION_H
#define PF_STATUS_SESSION_H
#include "status_lifecycle.h"
#include "status_poll_policy.h"

#define PF_WALK_SESSION_LIMIT_MS UINT64_C(300000)
#ifdef PF_R2_WALK_TEST
#define PF_SESSION_LIMIT_MS PF_WALK_SESSION_LIMIT_MS
#else
#define PF_SESSION_LIMIT_MS UINT64_C(60000)
#endif
#define PF_SESSION_GAP_MS UINT64_C(2000)
typedef struct {
    int active;
    pf_poll_view view;
    uint64_t started_ms,last_ms;
} pf_status_session;
/* Pure guard. Only an explicit toggle can start; invalidation never rearms.
 * busy denies start, not stop. Clock gap detection is an extra precaution,
 * not a substitute for verified awake/foreground semantics. */
int pf_status_session_step(pf_status_session *,pf_poll_view,pf_status_lifecycle,
                           int toggle,int busy,int failed);
/* Explicit admission for the separately compiled, supervised walk-test
 * candidate. Does not confer verified stock lifecycle semantics. */
int pf_status_session_step_admitted(pf_status_session *,pf_poll_view,int admitted,uint64_t now,
                                    int toggle,int busy,int failed);
#endif
