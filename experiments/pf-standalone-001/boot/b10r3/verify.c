/* File-only control. Close the descriptor within the X callback, then
 * publish the result on the next frame as in the simulated control. */
#define _GNU_SOURCE
#ifndef B10_R3
#error "compile the R3 control separately"
#endif
#include "probe.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#ifdef B10_R3_TEST
#define HELPER "build/check-input.elf"
#else
#define HELPER "/mnt/sdcard/cubegm/cores/pfb10.elf"
#endif

static const unsigned char expected[] = {
#include "image.inc"
};
_Static_assert(sizeof expected > 0 && sizeof expected <= 65536, "unexpected file size");

const char *b10_label(enum b10_state state)
{
    switch (state) {
    case B10_READY: return "READY";
    case B10_WAIT: return "WAITING";
    case B10_OPEN: return "OPEN FAILED";
    case B10_READ_ERROR: return "READ FAILED";
    case B10_MISMATCH: return "FILE MISMATCH";
    case B10_CLOSE_ERROR: return "CLOSE FAILED";
    case B10_FILE_OK: return "FILE MATCH";
    default: return "INVALID";
    }
}

static enum b10_state compare_file(int fd, int *error)
{
    unsigned char buf[1024];
    size_t pos = 0;
    for (unsigned attempt = 0; attempt < 128; ++attempt) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n < 0) {
            *error = errno;
            return B10_READ_ERROR;
        }
        if (!n) return pos == sizeof expected ? B10_FILE_OK : B10_MISMATCH;
        if ((size_t)n > sizeof expected - pos ||
            memcmp(buf, expected + pos, (size_t)n)) return B10_MISMATCH;
        pos += (size_t)n;
    }
    *error = EIO;
    return B10_READ_ERROR;
}

static enum b10_state verify(int *error)
{
    int fd = open(HELPER, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        *error = errno;
        return B10_OPEN;
    }
    enum b10_state result = compare_file(fd, error);
    if (close(fd) < 0) {
        *error = errno;
        return B10_CLOSE_ERROR;
    }
    return result;
}

void b10_reset(b10_probe *p)
{
    *p = (b10_probe){.parent = getpid(), .code = -1};
}

void b10_start(b10_probe *p)
{
    if (p->pending || p->state != B10_READY || p->runs) return;
    ++p->runs;
    p->result = verify(&p->error);
    p->pending = true;
    p->state = B10_WAIT;
}

void b10_poll(b10_probe *p)
{
    if (!p->pending || p->state != B10_WAIT) return;
    p->pending = false;
    p->state = p->result;
}

void b10_finish(b10_probe *p)
{
    p->pending = false;
}
