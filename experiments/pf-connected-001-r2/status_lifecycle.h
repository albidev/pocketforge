#ifndef PF_STATUS_LIFECYCLE_H
#define PF_STATUS_LIFECYCLE_H
#include <stdint.h>

/* Owner-thread observation contract. verified is true only when an actual
 * frontend adapter has established awake/foreground semantics, independent
 * board presence and a monotonic clock. Unknown is never an active gate.
 * Frame cadence, UI focus, wall clock and previous USB success alone are
 * insufficient. The stock implementation is intentionally fail-closed. */
typedef struct {
    int verified,awake,board_present;
    uint64_t now_ms;
} pf_status_lifecycle;
pf_status_lifecycle pf_status_lifecycle_observe(void);
#endif
