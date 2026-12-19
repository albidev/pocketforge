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
#include <time.h>

typedef struct {
    int fd;
    unsigned in, out;
} port;

static int bulk(port *p, unsigned ep, void *data, unsigned len, unsigned ms)
{
    struct usbdevfs_bulktransfer t = {.ep=ep, .len=len, .timeout=ms, .data=data};
    return ioctl(p->fd, USBDEVFS_BULK, &t);
}

/* Match the complete-line ESP-IDF prefix used by the Mac stream reader.
 * Never scan within a message for an expected acknowledgement. */
static int diagnostic(const char *s)
{
    for (int i=0; i<4 && s[0]=='\033' && s[1]=='['; ++i) {
        s += 2;
        size_t digits = strspn(s, "0123456789;");
        if (digits>16 || s[digits]!='m') return 0;
        s += digits+1;
    }
    if (!s[0] || !strchr("EWIDV",s[0]) || strncmp(s+1," (",2)) return 0;
    s += 3;
    size_t digits = strspn(s,"0123456789");
    return digits && digits<=16 && !strncmp(s+digits,") ",2);
}

static long long now_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (long long)t.tv_sec*1000 + t.tv_nsec/1000000;
}

static int exchange(port *p, const char *cmd, char line[65])
{
    int len = (int)strlen(cmd);
    int stream_cmd = !strcmp(cmd,"OPEN\n") || !strcmp(cmd,"RECV\n") ||
                     !strncmp(cmd,"SEND ",5) || !strcmp(cmd,"CLOSE\n");
    if (bulk(p, p->out, (void *)cmd, len, 200) != len) return 0;
    long long start = now_ms();
    if (start<0) return 0;
    char packet[64], pending[1025];
    size_t used=0, total=0;
    int skipped=0, replied=0;
    for (int i=0; i<(stream_cmd ? 512 : 8); ++i) {
        /* Bound the entire read even if each diagnostic arrives in tiny pieces. */
        long long now = now_ms();
        if (now<start || now-start>=3700) return 0;
        unsigned timeout = i && !stream_cmd ? 100 : 3000;
        unsigned left = (unsigned)(3700-(now-start));
        int n = bulk(p, p->in, packet, sizeof packet, timeout<left ? timeout : left);
        if (n<=0 || n>64 || memchr(packet,0,n)) return 0;
        total += (size_t)n;
        if (total>8192) return 0;
        for (int j=0; j<n; ++j) {
            if (used>=(stream_cmd ? 1024u : 64u)) return 0;
            pending[used++] = packet[j];
            if (packet[j]!='\n') continue;
            pending[used] = 0;
            if (stream_cmd && diagnostic(pending)) {
                if (++skipped>32) return 0;
            } else {
                if (replied || used>64) return 0;
                memcpy(line,pending,used+1);
                replied=1;
            }
            used=0;
        }
        if (replied && !used) return 1;
        if (replied && !stream_cmd) return 0;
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
