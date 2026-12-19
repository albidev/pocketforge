/* Inject deterministic errors separately from the real-file lifecycle test. */
#define _GNU_SOURCE
#include "probe.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const unsigned char image[] = {
#include "image.inc"
};
enum fault { OK, MISSING, SHORT, EXTRA, WRONG, READ_FAIL, CLOSE_FAIL, SLOW };
static enum fault fault;
static unsigned opens, closes, reads;
static size_t pos;

int __wrap_open(const char *path, int flags, ...)
{
    assert(!strcmp(path, "/mnt/sdcard/cubegm/cores/pfb10.elf"));
    assert(flags == (O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    ++opens;
    if (fault == MISSING) {
        errno = ENOENT;
        return -1;
    }
    return 17;
}

ssize_t __wrap_read(int fd, void *data, size_t count)
{
    assert(fd == 17 && !closes && count == 1024);
    ++reads;
    if (fault == READ_FAIL) {
        errno = EIO;
        return -1;
    }
    size_t size = sizeof image - (fault == SHORT);
    if (pos == size) {
        if (fault != EXTRA) return 0;
        *(unsigned char *)data = 42;
        return 1;
    }
    if (fault == SLOW) count = 1;
    if (count > size - pos) count = size - pos;
    memcpy(data, image + pos, count);
    pos += count;
    if (pos == size && fault == WRONG) ((unsigned char *)data)[count-1] ^= 1;
    return (ssize_t)count;
}

int __wrap_close(int fd)
{
    assert(fd == 17 && !closes);
    ++closes;
    if (fault == CLOSE_FAIL) {
        errno = EIO;
        return -1;
    }
    return 0;
}

static void check(enum fault f, enum b10_state state, int error)
{
    b10_probe p;
    fault = f;
    opens = closes = reads = pos = 0;
    b10_reset(&p);
    b10_finish(&p);
    assert(!opens);
    b10_start(&p);
    assert(p.pending && p.state == B10_WAIT && opens == 1 && closes == (f != MISSING));
    b10_start(&p);
    b10_poll(&p);
    b10_start(&p);
    b10_poll(&p);
    b10_finish(&p);
    assert(p.state == state && !p.pending && p.error == error);
    assert(p.runs == 1 && opens == 1 && closes == (f != MISSING));
    assert(!p.pid && p.code == -1 && reads <= 128);
    if (f == SLOW) assert(reads == 128);
    if (f == MISSING) assert(!reads);
    assert(strcmp(b10_label(state), "INVALID"));
}

int main(void)
{
    check(OK, B10_FILE_OK, 0);
    check(MISSING, B10_OPEN, ENOENT);
    check(SHORT, B10_MISMATCH, 0);
    check(EXTRA, B10_MISMATCH, 0);
    check(WRONG, B10_MISMATCH, 0);
    check(READ_FAIL, B10_READ_ERROR, EIO);
    check(CLOSE_FAIL, B10_CLOSE_ERROR, EIO);
    check(SLOW, B10_READ_ERROR, EIO);
    puts("[PASS] B10 R3 exact path, EOF, corruption, bounded reads, failures and close counts");
}
