#ifndef PF_STATUS_SOURCE_H
#define PF_STATUS_SOURCE_H
#include "status_worker.h"

/* Candidate callback only, not linked to the distributed core. No scheduling,
 * retries, configuration or generic payloads. Caller owns exclusive local
 * status I/O and must keep the source alive through worker join. The existing
 * USB routines do not establish a hard end-to-end shutdown deadline. */
int pf_status_local_source(void *context,pf_poll_view view,pf_status_sample *out);
#endif
