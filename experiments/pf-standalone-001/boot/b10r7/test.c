/* Virtual monotonic clock. Exercise production-sized budgets without sleeping. */
#include "session.h"
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>

static long long now, first, spacing, available, begin_cost, send_cost;
static unsigned size, reads, sent, attempts, finishes, interrupts;
static int broken_clock;
static const unsigned char normal[] = {1,2,3,4,5,6,7,8,9,10,11};

int __wrap_poll(struct pollfd *set, nfds_t n, int wait)
{
    assert(n == 1 && set->fd == 9 && set->events == POLLIN && wait > 0);
    if (interrupts) {
        --interrupts;
        ++now;
        errno = EINTR;
        return -1;
    }
    long long due = first + reads * spacing;
    if (reads == size || due > now + wait) {
        now += wait;
        return 0;
    }
    if (now < due) now = due;
    set->revents = POLLIN;
    return 1;
}

ssize_t __wrap_recv(int fd, void *data, size_t bytes, int flags)
{
    assert(fd == 9 && bytes == 2 && flags == (MSG_TRUNC|MSG_DONTWAIT) && reads < size);
    r5_packet msg = {reads + 1, normal[reads]};
    memcpy(data, &msg, sizeof msg);
    ++reads;
    return sizeof msg;
}

static long long clock_ms(void) { return broken_clock && attempts ? -1 : now; }
static int begin(void)
{
    assert(reads);
    ++attempts;
    now += begin_cost;
    return now >= available;
}
static int send_event(r5_packet msg)
{
    assert(msg.seq == sent + 1 && msg.event == normal[sent] && now >= available);
    ++sent;
    now += send_cost;
    return 1;
}
static int finish(void) { ++finishes; return 1; }

static void reset(void)
{
    now = first = spacing = available = begin_cost = send_cost = 0;
    reads = sent = attempts = finishes = interrupts = 0;
    broken_clock = 0;
    size = 11;
}

static void check(enum r7_result expected, unsigned forwarded)
{
    const r7_transport t = {clock_ms, begin, send_event, finish};
    assert(r7_run(9, &t, r7_default) == expected);
    assert(sent == forwarded && finishes == (attempts != 0));
}

int main(void)
{
    reset(); size = 0; interrupts = 2;
    check(R7_IDLE, 0);
    assert(!attempts && now == 300000);
    reset(); first = 299999; available = first + 44000;
    check(R7_DONE, 11);
    assert(now == first + 44000 && attempts == 45);
    reset(); first = 300000;
    check(R7_IDLE, 0);
    reset(); available = 45000;
    check(R7_OFFLINE, 0);
    assert(reads == 11 && now == 45000);
    reset(); spacing = 20000;
    check(R7_PARTIAL, 1);
    reset(); size = 10;
    check(R7_PARTIAL, 10);
    assert(now == 20000);
    reset(); spacing = 6000;
    check(R7_EXPIRED, 10);
    reset(); spacing = 5999;
    check(R7_DONE, 11);
    /* A synchronous adapter blocks collection past the gap, even with
     * the entire remaining trace already queued at time zero. */
    reset(); begin_cost = 21000;
    check(R7_PARTIAL, 0);
    assert(reads == 1 && now == 21000);
    puts("[PASS] R7 baseline: 1 of 11 consumed after 21s stalled begin");
    reset(); begin_cost = 45000;
    check(R7_OFFLINE, 0);
    reset(); broken_clock = 1;
    check(R7_IO, 0);
    reset(); spacing = 5999; send_cost = 100;
    check(R7_EXPIRED, 11);
    puts("[PASS] R7 virtual deadlines, late session, delayed gateway, cleanup and clock faults");
    return 0;
}
