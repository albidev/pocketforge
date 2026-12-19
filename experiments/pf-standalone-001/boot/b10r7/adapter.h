#ifndef PF_B10_R7_ADAPTER_H
#define PF_B10_R7_ADAPTER_H
#include "../b10r5/wire.h"
#include "../b10r5/mock_usb.h"
#include "session.h"

static port board = {7, 0x82, 2};
static unsigned attempts, claims;
static int held, opened, delayed, absent, live;

static int release(void)
{
    if (!held) return 1;
    unsigned iface = 1;
    held = 0;
    return ioctl(board.fd, USBDEVFS_RELEASEINTERFACE, &iface) == 0;
}

static int begin(void)
{
    ++attempts;
    if (absent || (delayed && attempts == 1)) return 0;
    if (delayed) mode = attempts == 2 ? OFFLINE : LOGGED;
    unsigned iface = 1;
    assert(!held && !opened);
    if (ioctl(board.fd, USBDEVFS_CLAIMINTERFACE, &iface)) return -1;
    held = 1;
    ++claims;
    reads = 0;
    unsigned char byte[64];
    int n = bulk(&board, board.in, byte, sizeof byte, 50);
    if (n != -1 || errno != ETIMEDOUT ||
        !expect(&board, "HELLO 1\n", "OK 1\n") ||
        !expect(&board, "CFG MODE\n", "CFG DEVELOPMENT\n")) return -1;
    char line[65];
    if (!exchange(&board, "NET STATUS\n", line)) return -1;
    if (!strcmp(line, "NET 1 1 0\n") || !strcmp(line, "NET 1 0 0\n") ||
        !strcmp(line, "NET 0 0 0\n")) return release() ? 0 : -1;
    if (strcmp(line, "NET 1 1 1\n") || !expect(&board, "OPEN\n", "OK OPEN\n")) return -1;
    opened = 1;
    return ready(&board) ? 1 : -1;
}

static int send_event(r5_packet msg)
{
    assert(held && opened);
    if (!forward(&board, msg)) return 0;
    if (live) {
        /* Expose the mock's acknowledged wire bytes before teardown. */
        if (fwrite(output + (sends - 1) * 9, 9, 1, stdout) != 1 || fflush(stdout)) return 0;
    }
    return 1;
}

static int finish(void)
{
    int ok = !opened || expect(&board, "CLOSE\n", "OK CLOSE\n");
    opened = 0;
    return release() && ok;
}

#endif
