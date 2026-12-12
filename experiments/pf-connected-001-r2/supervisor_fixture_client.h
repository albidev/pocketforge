#ifndef PF_SUPERVISOR_FIXTURE_CLIENT_H
#define PF_SUPERVISOR_FIXTURE_CLIENT_H
#include "supervisor_fixture_wire.h"

/* Synthetic private-channel client. No listener, connect, launch, waitpid,
 * thread, USB access or stock authority. Owner thread drives every step. */
typedef enum {
    PF_FC_CLOSED, PF_FC_ATTACH_SEND, PF_FC_ATTACH_WAIT, PF_FC_READY,
    PF_FC_BEGIN_SEND, PF_FC_BEGIN_WAIT, PF_FC_POLL_SEND, PF_FC_POLL_WAIT
} pf_fixture_client_phase;
typedef enum { PF_FC_WAIT, PF_FC_IDLE, PF_FC_RESULT, PF_FC_DENIED, PF_FC_DISCONNECTED } pf_fixture_client_event;
typedef struct {
    pf_fixture_client_phase phase;
    int fd;
    uint64_t epoch,last_ms,deadline_ms,next_poll_ms;
    pf_poll_view view;
    pf_status_client request;
} pf_fixture_client;
/* Zero-initialize. On success takes ownership of an already-connected
 * private AF_UNIX SOCK_SEQPACKET endpoint. Failure leaves fd to caller. */
bool pf_fixture_client_open(pf_fixture_client *,int fd,uint64_t epoch,uint64_t now);
bool pf_fixture_client_begin(pf_fixture_client *,pf_poll_view,uint64_t now);
/* One nonblocking send OR receive per step; no wait, no automatic reattach.
 * Deadline starts before BEGIN is sent, not on acknowledgement. */
pf_fixture_client_event pf_fixture_client_step(pf_fixture_client *,bool eligible,bool clock_ok,
                                               uint64_t now,pf_supervisor_reply *);
void pf_fixture_client_close(pf_fixture_client *);
#endif
