/* All USB calls in this executable resolve to the synthetic R5 adapter. */
#define __wrap_ioctl mock_ioctl
#include "../b10r7/adapter.h"
#undef __wrap_ioctl
#include "collector.h"
#include <sys/wait.h>

enum point { NONE, OPEN_ACK, SEND_ACK, CLOSE_ACK, RELEASE, LOST_WORKER, INVALID, PARTIAL };
static enum point stop_at;
static int control, blocked;
static unsigned acknowledged;

static void put(int fd, const void *buf, size_t n)
{
    assert(send(fd, buf, n, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)n);
}

static void get(int fd, void *buf, size_t n)
{
    assert(recv(fd, buf, n, MSG_TRUNC) == (ssize_t)n);
}

static void stall(void)
{
    blocked = 1;
    put(control, "B", 1);
    char resume;
    get(control, &resume, 1);
    assert(resume == 'R');
}

/* Stall after the simulated gateway accepted the command, before the
 * worker can observe its reply. RELEASE stalls before the ioctl. */
int __wrap_ioctl(int fd, unsigned long op, ...)
{
    va_list ap;
    va_start(ap, op);
    int rc;
    if (op == USBDEVFS_BULK) {
        struct usbdevfs_bulktransfer *t = va_arg(ap, struct usbdevfs_bulktransfer *);
        rc = mock_ioctl(fd, op, t);
        if (!blocked && t->ep == board.out && rc > 0 &&
            ((stop_at == OPEN_ACK && opens == 1) ||
             (stop_at == SEND_ACK && sends == 1) ||
             (stop_at == CLOSE_ACK && closes == 1))) stall();
    } else {
        unsigned *iface = va_arg(ap, unsigned *);
        if (!blocked && op == USBDEVFS_RELEASEINTERFACE && stop_at == RELEASE) stall();
        rc = mock_ioctl(fd, op, iface);
    }
    va_end(ap);
    return rc;
}

static int counted_send(r5_packet msg)
{
    if (!send_event(msg)) return 0;
    ++acknowledged;
    return 1;
}

static delivery worker(int queue, int gate)
{
    control = gate;
    mode = LOGGED;
    if (stop_at == LOST_WORKER) {
        r5_packet first;
        get(queue, &first, sizeof first);
        assert(first.seq == 1 && first.event == INIT_ENTER);
        close(queue);
        put(gate, "B", 1);
        _exit(3);
    }
    const r7_transport link = {now_ms, begin, counted_send, finish};
    const r7_limits limits = {3000, 3000, 1500, 5000, 150};
    enum r7_result rc = r7_run(queue, &link, limits);
    delivery report = {rc, acknowledged, claims, releases, opens, closes, sends, {0}};
    memcpy(report.wire, output, sizeof report.wire);
    return report;
}

static const unsigned char normal[] = {1,2,3,4,5,6,7,8,9,10,11};
static const unsigned char reverse[] = {1,2,3,4,5,6,7,10,11,8,9};
static const unsigned char no_key[] = {1,2,3,4,5,6,10,11,8,9};

static void run(enum point point, int resume, const unsigned char *events, unsigned count)
{
    int input[2], gate[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, input));
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, gate));
    stop_at = point;
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(input[0]);
        close(gate[0]);
        const r7_limits limits = {3000, 3000, 1000, 4000, 150};
        _exit(supervise(input[1], gate[1], worker, limits, resume ? 2500 : 350));
    }
    close(input[1]);
    close(gate[1]);
    int early = point == OPEN_ACK || point == SEND_ACK || point == LOST_WORKER;
    char barrier;
    for (unsigned i = 0; i < count; ++i) {
        if (i == 1 && early) {
            /* The suffix does not exist until the USB worker is stuck. */
            get(gate[0], &barrier, 1);
            assert(barrier == 'B');
        }
        r5_packet msg = {i+1, events[i]};
        if (point == INVALID && i == count - 1) msg.seq = 1;
        put(input[0], &msg, sizeof msg);
    }
    snapshot snap;
    get(input[0], &snap, sizeof snap);
    enum r7_result expected = point == INVALID ? R7_INVALID :
                              point == PARTIAL ? R7_PARTIAL : R7_DONE;
    assert(snap.result == expected && snap.count == count - (point == INVALID));
    assert(snap.queued == (point == LOST_WORKER ? 1 : snap.count));
    for (unsigned i = 0; i < snap.count; ++i)
        assert(snap.messages[i].seq == i+1 && snap.messages[i].event == events[i]);
    if (point == CLOSE_ACK || point == RELEASE) {
        get(gate[0], &barrier, 1);
        assert(barrier == 'B');
    }
    if (resume && point >= OPEN_ACK && point <= RELEASE)
        put(gate[0], "R", 1);

    outcome out;
    get(input[0], &out, sizeof out);
    close(input[0]);
    close(gate[0]);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status));
    assert(out.reaped && WEXITSTATUS(status) == (!resume || expected != R7_DONE));
    if (resume) {
        const delivery *d = &out.reply;
        assert(out.state == REPORTED);
        assert(d->result == (expected == R7_DONE ? R7_DONE : R7_PARTIAL));
        assert(d->acked == snap.count && d->sends == d->acked);
        assert(d->opens == 1 && d->closes == 1 && d->claims == 1 && d->releases == 1);
        for (unsigned i = 0; i < d->acked; ++i) {
            char frame[10];
            assert(snprintf(frame, sizeof frame, "R5:%02u:%02u\n", i+1, events[i]) == 9);
            assert(!memcmp(d->wire+i*9, frame, 9));
        }
    } else {
        assert(out.state == DEADLINE);
    }
    const char *names[] = {"ready","OPEN","SEND","CLOSE","RELEASE","worker-exit","invalid","partial"};
    printf("[PASS] R8 %s retained=%u queued=%u report=%s reaped=1\n",
           names[point], snap.count, snap.queued,
           !resume ? "unconfirmed" : expected == R7_DONE ? "complete" : "partial");
    fflush(stdout);
}

int main(void)
{
    for (enum point p = OPEN_ACK; p <= RELEASE; ++p) {
        run(p, 1, reverse, sizeof reverse);
        run(p, 0, normal, sizeof normal);
    }
    run(LOST_WORKER, 0, normal, sizeof normal);
    run(INVALID, 1, normal, sizeof normal);
    run(PARTIAL, 1, normal, 6);
    run(NONE, 1, no_key, sizeof no_key);
    puts("[PASS] R8 independent collection / synthetic USB only / no replay");
    return 0;
}
