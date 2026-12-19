#include "session.h"
#include <errno.h>
#include <poll.h>

const r7_limits r7_default = {300000, 45000, 20000, 60000, 1000};

typedef struct {
    r5_packet messages[11];
    unsigned count, sent;
    int complete;
} trace;

/* Same language as bridge.capture: six callbacks, optional menu key,
 * then both teardown pairs in either order. Never accept a subsequence. */
static int append(trace *t, r5_packet msg)
{
    unsigned n = t->count;
    if (t->complete || n >= 11 || msg.seq != n + 1) return 0;
    if (n < 6) {
        if (msg.event != INIT_ENTER + n) return 0;
    } else if (!(n == 6 && msg.event == MENU_KEY)) {
        unsigned base = 6 + (n > 6 && t->messages[6].event == MENU_KEY);
        unsigned pos = n - base;
        unsigned first = pos ? t->messages[base].event : msg.event;
        if (first != UNLOAD_ENTER && first != DEINIT_ENTER) return 0;
        unsigned other = first == UNLOAD_ENTER ? DEINIT_ENTER : UNLOAD_ENTER;
        if (msg.event != (pos < 2 ? first : other) + pos % 2) return 0;
        t->complete = pos == 3;
    }
    t->messages[t->count++] = msg;
    return 1;
}

static long long earlier(long long a, long long b) { return a < b ? a : b; }

static enum r7_result collect(int fd, const r7_transport *link, r7_limits l, int *attempted)
{
    trace t = {0};
    long long last = link->now();
    if (fd < 0 || last < 0 || !l.arm || !l.gateway || !l.gap || !l.total || !l.retry)
        return R7_IO;
    long long arm = last + l.arm, start = 0, gap = 0, retry = 0;
    int ready = 0;
    for (;;) {
        long long now = link->now();
        if (now < last) return R7_IO;
        last = now;
        long long wake = arm;
        if (!t.count) {
            if (now >= arm) return R7_IDLE;
        } else {
            wake = start + l.total;
            if (now >= wake) return R7_EXPIRED;
            if (!t.complete) {
                if (now >= gap) return R7_PARTIAL;
                wake = earlier(wake, gap);
            }
            if (!ready) {
                if (now >= start + l.gateway) return R7_OFFLINE;
                if (now >= retry) {
                    *attempted = 1;
                    int result = link->begin();
                    if (result < 0) return R7_LINK;
                    long long after = link->now();
                    if (after < now) return R7_IO;
                    last = after;
                    if (after >= start + l.gateway) return R7_OFFLINE;
                    ready = result == 1;
                    retry = after + l.retry;
                    continue;
                }
                wake = earlier(wake, earlier(start + l.gateway, retry));
            } else if (t.sent < t.count) {
                if (!link->send(t.messages[t.sent])) return R7_LINK;
                ++t.sent;
                continue;
            } else if (t.complete) {
                return R7_DONE;
            }
        }

        struct pollfd input = {.fd=fd, .events=POLLIN};
        int rc = poll(&input, 1, (int)earlier(wake - now, 300000));
        if (rc < 0 && errno == EINTR) continue;
        if (!rc) continue;
        if (rc < 0 || input.revents != POLLIN) return R7_IO;
        now = link->now();
        if (now < last) return R7_IO;
        if (now >= wake) continue; /* recheck all deadlines before consumption */
        last = now;
        r5_packet msg;
        ssize_t size = recv(fd, &msg, sizeof msg, MSG_DONTWAIT | MSG_TRUNC);
        if (size < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if (size < 0) return R7_IO;
        if (size != sizeof msg || !append(&t, msg)) return R7_INVALID;
        if (t.count == 1) start = retry = now;
        gap = now + l.gap;
    }
}

enum r7_result r7_run(int fd, const r7_transport *link, r7_limits limits)
{
    int attempted = 0;
    enum r7_result result = collect(fd, link, limits, &attempted);
    if (attempted && !link->finish()) return R7_CLEANUP;
    return result;
}
