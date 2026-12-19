/* Test-only replacement for named AF_UNIX creation on restricted Linux hosts.
 * stdin is the sending end of the datagram pair. Check the original flags. */
#include "trace.h"
#include <assert.h>
#include <string.h>
#include <unistd.h>
int __wrap_socket(int domain, int kind, int protocol)
{
    assert(domain == AF_UNIX && kind == (SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC) && !protocol);
    return dup(STDIN_FILENO);
}
ssize_t __wrap_sendto(int fd, const void *buf, size_t size, int flags,
                      const struct sockaddr *addr, socklen_t len)
{
    assert(flags == (MSG_DONTWAIT|MSG_NOSIGNAL) && len == R5_LEN && !memcmp(addr, &channel, len));
    return send(fd, buf, size, flags);
}
