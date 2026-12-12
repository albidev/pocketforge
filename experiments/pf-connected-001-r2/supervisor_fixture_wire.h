#ifndef PF_SUPERVISOR_FIXTURE_WIRE_H
#define PF_SUPERVISOR_FIXTURE_WIRE_H
#include "status_supervisor.h"
#include <stddef.h>

/* Test-only private packet format. No transport authority, paths or payloads. */
#define PF_FIXTURE_VERSION 1u
#define PF_FIXTURE_REQUEST_SIZE 16u
#define PF_FIXTURE_REPLY_SIZE 64u
typedef enum {
    PF_FIX_ATTACH=1, PF_FIX_BEGIN, PF_FIX_CANCEL, PF_FIX_POLL, PF_FIX_STATE
} pf_fixture_op;
typedef enum {
    PF_FIX_OK=1, PF_FIX_DENIED, PF_FIX_PENDING, PF_FIX_RESULT, PF_FIX_MALFORMED
} pf_fixture_code;
typedef struct { pf_fixture_op op; pf_poll_view view; uint64_t ticket; } pf_fixture_request;
bool pf_fixture_decode(const unsigned char *,size_t,pf_fixture_request *);
void pf_fixture_reply(unsigned char out[PF_FIXTURE_REPLY_SIZE],pf_fixture_op,pf_fixture_code,
                      pf_sup_phase,uint64_t epoch,uint64_t client,const pf_supervisor_reply *);
#endif
