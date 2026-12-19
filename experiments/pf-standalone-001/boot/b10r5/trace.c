/* One launch, no persistent descriptors, threads, USB or peer waits in the core. */
#include "trace.h"
#include <errno.h>
#include <unistd.h>

static unsigned sequence;
static unsigned seen;

void r5_mark(enum r5_event event)
{
    if (seen & (1u << event)) return;
    seen |= 1u << event;
    int saved = errno;
    r5_packet p = {++sequence, event};
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd >= 0) {
        (void)sendto(fd, &p, sizeof p, MSG_DONTWAIT | MSG_NOSIGNAL,
                     (const struct sockaddr *)&channel, R5_LEN);
        close(fd);
    }
    errno = saved;
}

void r5_begin(void)
{
    sequence = seen = 0;
    r5_mark(INIT_ENTER);
}
