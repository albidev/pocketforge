#ifndef PF_STATUS_INPUTS_H
#define PF_STATUS_INPUTS_H
#include "status_lifecycle.h"
#include "usb_discovery.h"

typedef enum { PF_PRESENCE_UNKNOWN=-1, PF_PRESENCE_ABSENT=0, PF_PRESENCE_CANDIDATE=1 } pf_presence;
typedef struct { int valid; uint64_t at_ms,last_ms; pf_presence presence; } pf_status_inputs;
/* Cached metadata candidate, not identity or live-device proof. */
pf_presence pf_status_presence(const pf_usb_snapshot *);
typedef pf_usb_snapshot (*pf_status_metadata_source)(void *);
/* Refresh only on explicit request or an active session's one-second cadence.
 * The provider never marks foreground/lifecycle verified. No I/O on inactive views.
 * A slow/failed scan or clock failure invalidates the cache. */
pf_status_lifecycle pf_status_inputs_observe(pf_status_inputs *,int in_view,int request,int active,
                                            pf_status_metadata_source,void *);
pf_usb_snapshot pf_status_metadata_stock(void *);
#endif
