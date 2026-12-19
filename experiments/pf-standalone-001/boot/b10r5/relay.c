#include "wire.h"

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
