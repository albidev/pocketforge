#define _POSIX_C_SOURCE 200809L
#include "collector.h"
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int output_fd;
static snapshot local;

static long long millis(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int ok(void) { return 1; }

static int retain(r5_packet msg)
{
    if (local.count >= 11) return 0;
    local.messages[local.count++] = msg;
    /* Preserve local evidence after a dead worker or a full queue.
     * Once there is a gap, never forward a suffix or replay a prefix. */
    if (local.queued + 1 == local.count &&
        send(output_fd, &msg, sizeof msg, MSG_DONTWAIT | MSG_NOSIGNAL) == sizeof msg)
        ++local.queued;
    return 1;
}

static enum outcome receive_report(int fd, delivery *reply, unsigned budget)
{
    long long start = millis();
    if (start < 0) return WORKER_ERROR;
    for (;;) {
        long long now = millis();
        if (now < start) return WORKER_ERROR;
        long long left = start + budget - now;
        if (left <= 0) return DEADLINE;
        struct pollfd p = {.fd=fd, .events=POLLIN};
        int rc = poll(&p, 1, (int)left);
        if (!rc) return DEADLINE;
        if (rc < 0 && errno == EINTR) continue;
        if (rc < 0 || !(p.revents & POLLIN)) return WORKER_ERROR;
        ssize_t n = recv(fd, reply, sizeof *reply, MSG_DONTWAIT | MSG_TRUNC);
        if (n < 0 && errno == EINTR) continue;
        if (n != sizeof *reply) return WORKER_ERROR;
        now = millis();
        if (now < start) return WORKER_ERROR;
        return now >= start + budget ? DEADLINE : REPORTED;
    }
}

static int reap(pid_t pid, int *status)
{
    /* Bound housekeeping even if a future adapter enters uninterruptible I/O. */
    for (unsigned i = 0; i < 100; ++i) {
        pid_t rc = waitpid(pid, status, WNOHANG);
        if (rc == pid) return 1;
        if (rc < 0 && errno != EINTR) return 0;
        nanosleep(&(struct timespec){.tv_nsec=5000000}, NULL);
    }
    return 0;
}

static int run(int input, int gate, worker_fn worker, r7_limits limits,
               unsigned drain_ms, snapshot *trace, outcome *result)
{
    int q[2];
    if (!drain_ms || drain_ms > 60000 ||
        socketpair(AF_UNIX, SOCK_DGRAM, 0, q)) return 2;
    /* A failed send to the disconnected queue can discard a pending
     * datagram travelling in the opposite direction. Keep the final
     * report separate, including when a handshake fails mid-trace. */
    int reports[2];
    if (socketpair(AF_UNIX, SOCK_DGRAM, 0, reports)) {
        close(q[0]);
        close(q[1]);
        return 2;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(reports[0]);
        close(reports[1]);
        close(q[0]);
        close(q[1]);
        return 2;
    }
    if (!pid) {
        close(input);
        close(reports[0]);
        close(q[0]);
        delivery result = worker(q[1], gate);
        ssize_t n = send(reports[1], &result, sizeof result, MSG_NOSIGNAL | MSG_DONTWAIT);
        _exit(n == sizeof result ? 0 : 2);
    }
    close(reports[1]);
    if (gate >= 0) close(gate);
    close(q[1]);
    output_fd = q[0];
    local = (snapshot){0};
    const r7_transport sink = {millis, ok, retain, ok};
    local.result = r7_run(input, &sink, limits);
    int flags = MSG_NOSIGNAL | MSG_DONTWAIT;
    int delivered = 1;
    if (trace) *trace = local;
    else delivered = send(input, &local, sizeof local, flags) == sizeof local;

    outcome out = {0};
    out.state = receive_report(reports[0], &out.reply, drain_ms);
    close(reports[0]);
    close(q[0]);
    /* Only the private synthetic child is targeted. Never infer a USB
     * CLOSE, peer receipt or interface release from process death. */
    if (out.state != REPORTED) kill(pid, SIGKILL);
    int status = 0;
    out.reaped = reap(pid, &status);
    if (!out.reaped && out.state == REPORTED) {
        kill(pid, SIGKILL);
        out.reaped = reap(pid, &status);
        out.state = WORKER_ERROR;
    }
    if (out.state == REPORTED && (!WIFEXITED(status) || WEXITSTATUS(status)))
        out.state = WORKER_ERROR;
    if (result) *result = out;
    else if (send(input, &out, sizeof out, flags) != sizeof out) return 2;
    return delivered && out.reaped && out.state == REPORTED &&
           local.result == R7_DONE && local.queued == local.count &&
           out.reply.result == R7_DONE && out.reply.acked == local.count ? 0 : 1;
}

int supervise(int input, int gate, worker_fn worker, r7_limits limits, unsigned drain_ms)
{
    return run(input, gate, worker, limits, drain_ms, NULL, NULL);
}

int supervise_local(int input, worker_fn worker, r7_limits limits, unsigned drain_ms,
                    snapshot *trace, outcome *result)
{
    if (!trace || !result) return 2;
    return run(input, -1, worker, limits, drain_ms, trace, result);
}
