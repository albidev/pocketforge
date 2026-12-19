/* Linux, development gateway only. Never linked into the unloadable core. */
#define _GNU_SOURCE
#include "trace.h"
#include "usb_discovery.h"
#include <errno.h>
#include <linux/usbdevice_fs.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

typedef struct {
    int fd;
    unsigned in, out;
} port;

static int bulk(port *p, unsigned ep, void *data, unsigned len, unsigned ms)
{
    struct usbdevfs_bulktransfer t = {.ep=ep, .len=len, .timeout=ms, .data=data};
    return ioctl(p->fd, USBDEVFS_BULK, &t);
}

static int exchange(port *p, const char *cmd, char line[65])
{
    int len = (int)strlen(cmd);
    if (bulk(p, p->out, (void *)cmd, len, 200) != len) return 0;
    int used = 0;
    for (int i=0; i<8 && used<64; ++i) {
        int n = bulk(p, p->in, line+used, 64-used, i ? 100 : 3000);
        if (n <= 0 || n > 64-used || memchr(line+used, 0, n)) return 0;
        used += n;
        char *end = memchr(line, '\n', used);
        if (end) {
            line[used] = 0;
            return end == line+used-1;
        }
    }
    return 0;
}

static int expect(port *p, const char *cmd, const char *expected)
{
    char line[65];
    return exchange(p, cmd, line) && !strcmp(line, expected);
}

static int ready(port *p)
{
    static const char banner[] = "5046350a"; /* PF5 LF */
    size_t pos = 0;
    for (int i=0; i<12; ++i) {
        char line[65];
        if (!exchange(p, "RECV\n", line)) return 0;
        if (!strcmp(line, "WAIT\n")) continue;
        if (strncmp(line, "DATA ", 5)) return 0;
        size_t n = strlen(line+5)-1;
        if (!n || n%2 || pos+n>8 || memcmp(banner+pos, line+5, n)) return 0;
        pos += n;
        if (pos == 8) return 1;
    }
    return 0;
}

static int forward(port *p, r5_packet packet)
{
    /* Encode only enumerated event IDs. No command/data passthrough. */
    char frame[10], cmd[25] = "SEND ";
    if (snprintf(frame, sizeof frame, "R5:%02u:%02u\n",
                 (unsigned)packet.seq, (unsigned)packet.event) != 9) return 0;
    for (int i=0; i<9; ++i)
        snprintf(cmd+5+2*i, 3, "%02x", (unsigned char)frame[i]);
    cmd[23]='\n';
    return expect(p, cmd, "OK SEND\n");
}

static int pump(port *p, int fd)
{
    unsigned seen = 0;
    for (unsigned i=1; i<=LOAD_FAILED; ++i) {
        struct pollfd wait = {.fd=fd,.events=POLLIN};
        if (poll(&wait, 1, 20000)!=1 || wait.revents!=POLLIN) return 0;
        r5_packet packet;
        if (recv(fd, &packet, sizeof packet, MSG_TRUNC|MSG_DONTWAIT)!=sizeof packet ||
            packet.seq!=i || !packet.event || packet.event>LOAD_FAILED ||
            (seen & (1u << packet.event)) || (i==1 && packet.event!=INIT_ENTER)) return 0;
        seen |= 1u << packet.event;
        if (!forward(p, packet) || packet.event==LOAD_FAILED) return 0;
        if ((seen & (1u<<DEINIT_END)) && (seen & (1u<<UNLOAD_END))) return 1;
    }
    return 0;
}

static int stream(port *p)
{
    unsigned char byte[64];
    int n = bulk(p, p->in, byte, 64, 50);
    if (n==0) n = bulk(p, p->in, byte, 64, 50);
    if (n!=-1 || errno!=ETIMEDOUT) return 0;
    if (!expect(p, "HELLO 1\n", "OK 1\n") ||
        !expect(p, "CFG MODE\n", "CFG DEVELOPMENT\n") ||
        !expect(p, "NET STATUS\n", "NET 1 1 1\n") ||
        !expect(p, "OPEN\n", "OK OPEN\n")) return 0;
    int ok = 0;
    if (ready(p)) {
        int fd = socket(AF_UNIX, SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK, 0);
        if (fd>=0) {
            if (!bind(fd, (const struct sockaddr *)&channel, R5_LEN)) {
                puts("R5 relay ready");
                fflush(stdout);
                ok = pump(p, fd);
            }
            if (close(fd)) ok = 0;
        }
    }
    return expect(p, "CLOSE\n", "OK CLOSE\n") && ok;
}

static int completed;

void r5_claim(int fd, unsigned iface, unsigned in, unsigned out)
{
    if (ioctl(fd, USBDEVFS_CLAIMINTERFACE, &iface)) return;
    port board = {fd, in, out};
    int ok = stream(&board);
    completed = ioctl(fd, USBDEVFS_RELEASEINTERFACE, &iface)==0 && ok;
}

#ifndef R5_TEST
extern int r5_discover(void);
int main(int argc, char **argv)
{
    if (argc!=2 || strcmp(argv[1], "--otg-lab")) return 2;
    if (!r5_discover() || !completed) {
        fputs("R5 incomplete, check receiver and reset lab session\n", stderr);
        return 1;
    }
    puts("R5 relay complete, verify Mac receipt");
    return 0;
}
#endif
