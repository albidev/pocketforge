/* Only the synthetic adapter is linked. No discovery, device paths or real USB. */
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

static int scenario(const char *arg)
{
    if (!strcmp(arg, "ready")) mode = LOGGED;
    else if (!strcmp(arg, "live")) live = delayed = 1;
    else if (!strcmp(arg, "delayed")) delayed = 1;
    else if (!strcmp(arg, "absent")) absent = 1;
    else if (!strcmp(arg, "offline")) mode = OFFLINE;
    else if (!strcmp(arg, "protected")) mode = PROTECTED;
    else if (!strcmp(arg, "stale")) mode = STALE;
    else if (!strcmp(arg, "lost")) mode = LOST;
    else if (!strcmp(arg, "bad-banner")) mode = BAD_BANNER;
    else if (!strcmp(arg, "bad-close")) mode = BAD_CLOSE;
    else if (!strcmp(arg, "release-failed")) mode = FAILED_RELEASE;
    else return 0;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 2 || !scenario(argv[1])) return 2;
#ifdef R7_NAMED
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0) return 3;
    if (bind(fd, (const struct sockaddr *)&channel, R5_LEN)) {
        close(fd);
        return 3;
    }
#else
    int fd = STDIN_FILENO; /* inherited Unix datagram pair in host tests */
#endif
    const r7_transport link = {now_ms, begin, send_event, finish};
    /* Accelerated fixture deadlines. No path to physical transport. */
    r7_limits limits = {3000, 1500, 1000, 2500, 150};
    puts("R7 ARMED");
    fflush(stdout);
    enum r7_result result = r7_run(fd, &link, limits);
    if (close(fd)) result = R7_IO;
    static const char *names[] = {"DONE","IDLE","OFFLINE","PARTIAL","EXPIRED",
                                  "INVALID","LINK","CLEANUP","IO"};
    assert(!held && !opened && releases == claims && opens <= 1 && closes <= opens);
    printf("R7 %s attempts=%u claims=%u releases=%u opens=%u closes=%u sends=%u\n",
           names[result], attempts, claims, releases, opens, closes, sends);
    if (!live && mode != LOST && sends) fwrite(output, 9, sends, stdout);
    return result == R7_DONE ? 0 : 1;
}
