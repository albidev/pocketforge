#ifndef PF_R7_SESSION_H
#define PF_R7_SESSION_H
#include "../b10r5/trace.h"

/* Deadlines in monotonic milliseconds. No USB activity during arm. */
typedef struct {
    unsigned arm, gateway, gap, total, retry;
} r7_limits;
extern const r7_limits r7_default;

typedef struct {
    long long (*now)(void);
    int (*begin)(void); /* 0 retry before OPEN, 1 open + ready, -1 fatal */
    int (*send)(r5_packet packet);
    int (*finish)(void); /* clean up even after a failed begin */
} r7_transport;

enum r7_result {
    R7_DONE, R7_IDLE, R7_OFFLINE, R7_PARTIAL, R7_EXPIRED,
    R7_INVALID, R7_LINK, R7_CLEANUP, R7_IO
};

/* One session. Caller owns the already listening SOCK_DGRAM descriptor. */
enum r7_result r7_run(int fd, const r7_transport *link, r7_limits limits);
#endif
