/* A single fixed Linux helper, no command interpreter, arbitrary paths or signals
 * to other processes. Never touch the frontend's signal dispositions. */
#define _GNU_SOURCE
#include "probe.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef B10_HOST_TEST
#define HELPER "build/fixture.elf"
#else
#define HELPER "/mnt/sdcard/cubegm/cores/pfb10.elf"
#endif

static const unsigned char expected_image[] = {
#include "image.inc"
};
_Static_assert(sizeof expected_image <= 65536, "unexpected helper size");

const char *b10_label(enum b10_state state)
{
    static const char *const labels[] = {
        "READY", "OPEN FAILED", "FILE MISMATCH", "SIGCHLD BUSY", "FORK FAILED",
        "WAITING", "WAIT TOO LONG", "EXEC DENIED", "BAD ELF", "EXEC FAILED",
        "WAIT FAILED", "SIGNALED", "WRONG EXIT", "ELF PASS", "LATE EXIT"
    };
    return (unsigned)state < sizeof labels / sizeof labels[0] ? labels[state] : "UNKNOWN";
}

void b10_reset(b10_probe *p)
{
    if (!p->pending)
        *p = (b10_probe){.parent = getpid(), .code = -1};
}

/* Compare every byte, require exact EOF and keep the same open file for exec.
 * The helper remains subject to kernel permissions and mount policy. */
static bool matches(int fd)
{
    unsigned char buf[1024];
    size_t pos = 0;
    for (unsigned attempt = 0; attempt < 128; attempt++) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (!n) return pos == sizeof expected_image;
        if (n < 0 || (size_t)n > sizeof expected_image - pos ||
            memcmp(buf, expected_image + pos, (size_t)n)) return false;
        pos += (size_t)n;
    }
    return false;
}

enum { DENIED = 201, FORMAT = 202, FAILED = 203 };

void b10_start(b10_probe *p)
{
    if (p->pending || p->state != B10_READY) return;
    struct sigaction action;
    if (sigaction(SIGCHLD, NULL, &action) || action.sa_handler != SIG_DFL ||
        (action.sa_flags & SA_NOCLDWAIT)) {
        p->state = B10_REAPER;
        return;
    }
    int fd = open(HELPER, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        p->error = errno;
        p->state = B10_OPEN;
        return;
    }
    if (!matches(fd)) {
        close(fd);
        p->state = B10_MISMATCH;
        return;
    }
    char path[48];
    int n = snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
    if (n < 0 || (size_t)n >= sizeof path) {
        close(fd);
        p->state = B10_EXEC;
        return;
    }
    char *const argv[] = {HELPER, NULL};
    char *const envp[] = {NULL};
    pid_t pid = fork();
    if (pid == 0) {
        /* No frontend callbacks, stdio, allocation or return to core code. */
        execve(path, argv, envp);
        int e = errno;
        _exit(e == EACCES || e == EPERM ? DENIED : e == ENOEXEC ? FORMAT : FAILED);
    }
    int saved = errno;
    close(fd);
    if (pid < 0) {
        p->error = saved;
        p->state = B10_FORK;
        return;
    }
    p->pid = pid;
    p->pending = true;
    p->state = B10_WAIT;
}

void b10_poll(b10_probe *p)
{
    if (!p->pending) return;
    int status = 0;
    pid_t result = waitpid(p->pid, &status, WNOHANG);
    if (!result || (result < 0 && errno == EINTR)) {
        if (p->polls < 120 && ++p->polls == 120) p->state = B10_LATE;
        return;
    }
    p->pending = false;
    if (result != p->pid) {
        p->error = result < 0 ? errno : 0;
        p->state = B10_LOST;
        return;
    }
    if (!WIFEXITED(status)) {
        p->state = B10_SIGNAL;
        return;
    }
    p->code = WEXITSTATUS(status);
    if (p->state == B10_LATE) p->state = B10_TIMEOUT;
    else if (p->code == DENIED) p->state = B10_DENIED;
    else if (p->code == FORMAT) p->state = B10_FORMAT;
    else if (p->code == FAILED) p->state = B10_EXEC;
    else if (p->pid > 0 && p->pid != p->parent && p->code == b10_expected(p->pid))
        p->state = B10_PASS;
    else p->state = B10_BAD_EXIT;
}

void b10_finish(b10_probe *p)
{
    /* No worker thread can outlive dlclose. Do not block on a wedged SD,
     * kill a possibly recycled PID or reap any other frontend child. */
    const struct timespec nap = {0, 1000000};
    for (unsigned i = 0; i < 100 && p->pending; i++) {
        b10_poll(p);
        if (p->pending) nanosleep(&nap, NULL);
    }
    if (p->pending) p->state = B10_LATE;
}
