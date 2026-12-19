/* Only the synthetic adapter is linked. No discovery, device paths or real USB. */
#include "adapter.h"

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
