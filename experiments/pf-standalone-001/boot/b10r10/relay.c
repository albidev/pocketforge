/* One independent session in an isolated Linux lab. Mock transport only. */
#ifndef R5_FIXTURE
#error "R10 requires the isolated test channel"
#endif
#include "../b10r7/adapter.h"
#include "../b10r8/collector.h"

static int stall;
static unsigned acked;

static int forward_one(r5_packet msg)
{
    if (!send_event(msg)) return 0;
    if (stall && !acked) sleep(5); /* Simulated loss of the first acknowledgement. */
    ++acked;
    return 1;
}

static delivery worker(int queue, int gate)
{
    assert(gate == -1);
#ifdef R10_INHERITED
    printf("R10 WORKER %ld\n", (long)getpid());
    fflush(stdout);
#endif
    mode = LOGGED;
    const r7_limits limits = {2000, 2000, 1500, 5000, 100};
    const r7_transport link = {now_ms, begin, forward_one, finish};
    enum r7_result rc = r7_run(queue, &link, limits);
    delivery report = {rc, acked, claims, releases, opens, closes, sends, {0}};
    memcpy(report.wire, output, sizeof report.wire);
    return report;
}

static int session(int input)
{
    /* A peek preserves the first event for both R7 validators. Only the
     * collector reads this socket, and no sender receives a response. */
    struct pollfd event = {.fd=input, .events=POLLIN};
    puts("R10 ARMED");
    fflush(stdout);
    int rc = poll(&event, 1, 3000);
    if (!rc) {
        puts("R10 IDLE worker=0");
        return 4;
    }
    if (rc < 0 || event.revents != POLLIN) return 2;
    r5_packet first;
    ssize_t n = recv(input, &first, sizeof first, MSG_PEEK | MSG_TRUNC | MSG_DONTWAIT);
    if (n < 0) return 2;
    if (n != sizeof first || first.seq != 1 || first.event != INIT_ENTER) {
        puts("R10 INVALID worker=0");
        return 5;
    }
    const r7_limits limits = {1000, 2000, 1200, 4500, 100};
    snapshot trace;
    outcome result;
    rc = supervise_local(input, worker, limits, 1800, &trace, &result);
    if (rc == 2 || !result.reaped) return 2;
    if (result.state != REPORTED) {
        if (result.state != DEADLINE) return 2;
        printf("R10 UNCONFIRMED retained=%u queued=%u reaped=1\n", trace.count, trace.queued);
        return 6;
    }
    const delivery *d = &result.reply;
    if (d->claims != 1 || d->releases != 1 || d->opens != 1 || d->closes != 1 ||
        trace.count != trace.queued || d->acked != trace.count || d->sends != d->acked)
        return 2;
    if (rc && (trace.result != R7_PARTIAL || d->result != R7_PARTIAL)) return 2;
    for (unsigned i = 0; i < d->acked; ++i) {
        char frame[10];
        if (snprintf(frame, sizeof frame, "R5:%02u:%02u\n", i+1, trace.messages[i].event) != 9 ||
            memcmp(frame, d->wire+9*i, 9)) return 2;
    }
    printf("R10 %s retained=%u acked=%u close=1 release=1 reaped=1\n",
           rc ? "PARTIAL" : "DONE", trace.count, d->acked);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    stall = !strcmp(argv[1], "stall");
    if (!stall && strcmp(argv[1], "observe")) return 2;
#ifdef R10_INHERITED
    int fd = STDIN_FILENO;
#else
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) return 2;
    if (bind(fd, (const struct sockaddr *)&channel, R5_LEN)) {
        int busy = errno == EADDRINUSE;
        close(fd);
        if (busy) puts("R10 BUSY worker=0");
        return busy ? 3 : 2;
    }
#endif
    int status = session(fd);
    return close(fd) ? 2 : status;
}
