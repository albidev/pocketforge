/* Private pipes or socket pairs only. No device discovery or live USB. */
#define __wrap_ioctl mock_ioctl
#include "../b10r7/adapter.h"
#undef __wrap_ioctl
#include "../b10r8/collector.h"
#include "retro.h"
#include <sys/wait.h>

enum scenario { FORWARD, BACKWARD, CONSUMED, BOTH, RESUME, STALL,
                CLOSE_STALL, NO_REPORT, TRUNCATE, BAD_READY };
static enum scenario trial;
static int control, frame_gate;
static unsigned acked;

static void put(int fd, char byte)
{
    assert(send(fd, &byte, 1, MSG_DONTWAIT | MSG_NOSIGNAL) == 1);
}

static void expect_byte(int fd, char byte)
{
    char got;
    assert(recv(fd, &got, 1, MSG_TRUNC) == 1 && got == byte);
}

static int stuck_send(void) { return trial == STALL || trial == RESUME; }

/* Hold the synthetic frontend between frames, outside the core. */
extern int r5_frontend(int argc, char **argv);
extern void __real_retro_run(void);
extern void __real_retro_set_input_state(retro_input_state_t);
static retro_input_state_t buttons;

static int16_t filtered(unsigned p, unsigned d, unsigned i, unsigned id)
{
    int16_t value = buttons(p, d, i, id);
    if ((trial == CONSUMED || trial == BOTH) && (id == 2 || id == 3)) return 0;
    return value;
}

void __wrap_retro_set_input_state(retro_input_state_t fn)
{
    buttons = fn;
    __real_retro_set_input_state(filtered);
}

void __wrap_retro_run(void)
{
    static unsigned calls;
    __real_retro_run();
    if (++calls == 1) expect_byte(frame_gate, 'G');
}

/* The stream is independent of the worker report. Bytes leave the mock
 * when it accepts SEND, even if the acknowledgement is subsequently lost. */
static void peer_banner(void)
{
    unsigned char b[4];
    for (unsigned i = 0; i < sizeof b; ++i)
        assert(read(STDIN_FILENO, b+i, 1) == 1);
    static char line[16];
    assert(snprintf(line, sizeof line, "DATA %02x%02x%02x%02x\n",
                    b[0], b[1], b[2], b[3]) == 14);
    answer = line;
}

int __wrap_ioctl(int fd, unsigned long op, ...)
{
    va_list ap;
    va_start(ap, op);
    if (op != USBDEVFS_BULK) {
        unsigned *iface = va_arg(ap, unsigned *);
        va_end(ap);
        return mock_ioctl(fd, op, iface);
    }
    struct usbdevfs_bulktransfer *t = va_arg(ap, struct usbdevfs_bulktransfer *);
    va_end(ap);
    unsigned before = sends, closing = closes;
    int rc = mock_ioctl(fd, op, t);
    if (rc <= 0 || t->ep != board.out) return rc;
    if (t->len == 5 && !memcmp(t->data, "RECV\n", 5)) peer_banner();
    if (before != sends) {
        size_t len = trial == TRUNCATE && sends == 11 ? 5 : 9;
        assert(write(STDOUT_FILENO, output + before*9, len) == (ssize_t)len);
        if (stuck_send() && sends == 1) {
            put(control, 'S');
            expect_byte(control, 'R');
        }
    }
    if (trial == CLOSE_STALL && closing != closes) {
        put(control, 'C');
        expect_byte(control, 'R');
    }
    return rc;
}

static int counted_send(r5_packet msg)
{
    if (!send_event(msg)) return 0;
    if (++acked == 6 && !stuck_send()) put(control, 'P');
    return 1;
}

static delivery worker(int queue, int gate)
{
    control = gate;
    mode = LOGGED;
    const r7_limits limits = {4000, 3000, 2500, 6500, 150};
    const r7_transport link = {now_ms, begin, counted_send, finish};
    enum r7_result rc = r7_run(queue, &link, limits);
    if (trial == BAD_READY) {
        assert(rc == R7_LINK && !acked && !sends);
        close(queue);
        put(gate, 'B');
    }
    if (trial == NO_REPORT) {
        assert(rc == R7_DONE && acked == 11 && closes == 1 && releases == 1);
        put(gate, 'L');
        _exit(3);
    }
    delivery result = {rc, acked, claims, releases, opens, closes, sends, {0}};
    memcpy(result.wire, output, sizeof result.wire);
    return result;
}

static void exited(pid_t pid, int code)
{
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == code);
}

int main(int argc, char **argv)
{
    const char *names[] = {"normal","reverse","consumed","both","resume","stall",
                           "close","lost","truncate","bad-ready"};
    if (argc != 2) return 2;
    unsigned n = 0;
    while (n < sizeof names / sizeof *names && strcmp(names[n], argv[1])) ++n;
    if (n == sizeof names / sizeof *names) return 2;
    trial = (enum scenario)n;
    int reverse = trial == BACKWARD || trial == BOTH || trial == RESUME;
    int no_key = trial == CONSUMED || trial == BOTH;
    int missing = trial == NO_REPORT || trial == CLOSE_STALL || trial == STALL;
    int failed = missing || trial == BAD_READY;

    int input[2], gate[2], frame[2];
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, input));
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, gate));
    assert(!socketpair(AF_UNIX, SOCK_DGRAM, 0, frame));
    pid_t collector = fork();
    assert(collector >= 0);
    if (!collector) {
        close(input[0]); close(gate[0]); close(frame[0]); close(frame[1]);
        const r7_limits limits = {4000, 3000, 2000, 6000, 150};
        _exit(supervise(input[1], gate[1], worker, limits, missing ? 500 : 3000));
    }
    close(input[1]); close(gate[1]);
    pid_t frontend = fork();
    assert(frontend >= 0);
    if (!frontend) {
        close(gate[0]); close(frame[0]);
        frame_gate = frame[1];
        assert(dup2(input[0], STDIN_FILENO) == STDIN_FILENO);
        close(input[0]);
        assert(dup2(STDERR_FILENO, STDOUT_FILENO) == STDOUT_FILENO);
        char *args[] = {"frontend", reverse ? "reverse" : "normal", NULL};
        int rc = r5_frontend(2, args);
        fflush(stdout);
        _exit(rc);
    }
    close(frame[1]);
    expect_byte(gate[0], trial == BAD_READY ? 'B' : stuck_send() ? 'S' : 'P');
    put(frame[0], 'G');
    close(frame[0]);
    exited(frontend, 0);
    snapshot snap;
    assert(recv(input[0], &snap, sizeof snap, MSG_TRUNC) == sizeof snap);
    assert(snap.result == R7_DONE && snap.count == (no_key ? 10u : 11u));
    for (unsigned i = 0; i < snap.count; ++i) {
        unsigned id = i + 1 + (no_key && i >= 6);
        if (reverse && id >= 8) id = id < 10 ? id+2 : id-2;
        assert(snap.messages[i].seq == i+1 && snap.messages[i].event == id);
    }
    if (trial == BAD_READY) assert(snap.queued >= 1 && snap.queued <= 6);
    else assert(snap.queued == snap.count);
    if (trial == RESUME) put(gate[0], 'R');
    if (trial == CLOSE_STALL) expect_byte(gate[0], 'C');
    if (trial == NO_REPORT) expect_byte(gate[0], 'L');

    outcome out;
    assert(recv(input[0], &out, sizeof out, MSG_TRUNC) == sizeof out);
    close(input[0]); close(gate[0]);
    exited(collector, failed);
    assert(out.reaped && out.state == (missing ? DEADLINE : REPORTED));
    if (!missing) {
        delivery *d = &out.reply;
        assert(d->result == (trial == BAD_READY ? R7_LINK : R7_DONE));
        assert(d->claims == 1 && d->releases == 1 && d->opens == 1 && d->closes == 1);
        assert(d->acked == (trial == BAD_READY ? 0u : snap.count) && d->acked == d->sends);
    }
    fprintf(stderr, "R9 %s retained=%u report=%s reaped=1\n", names[n], snap.count,
            missing ? "unknown" : failed ? "failed" : "complete");
    return failed;
}
