#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "desktop_apps.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef PF_DESKTOP_APPS_READ
ssize_t PF_DESKTOP_APPS_READ(int fd, void *buffer, size_t count);
#else
#define PF_DESKTOP_APPS_READ read
#endif

static pf_apps_status load_index(const char *path, unsigned char *bytes, pf_registry *view)
{
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0) {
        return PF_APPS_UNAVAILABLE;
    }
    struct stat info;
    size_t size = 0;
    pf_apps_status status = PF_APPS_UNAVAILABLE;
    if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode)) {
        const size_t limit = PF_REGISTRY_MAX_BYTES + 1;
        while (size < limit) {
            ssize_t n = PF_DESKTOP_APPS_READ(fd, bytes + size, limit - size);
            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n < 0) {
                goto done;
            }
            if (!n) {
                break;
            }
            size += (size_t)n;
        }
        pf_registry_status opened = pf_registry_open(view, bytes, size);
        status = opened == PF_REGISTRY_OK ? PF_APPS_READY :
            opened == PF_REGISTRY_VERSION ? PF_APPS_VERSION : PF_APPS_INVALID;
    }
done:
    close(fd);
    return status;
}

void pf_desktop_attach_apps(pf_launcher *state, const char *path, unsigned char *bytes)
{
    pf_registry view = {0};
    pf_apps_status status = path ? load_index(path, bytes, &view) : PF_APPS_OFF;
    pf_launcher_set_registry(state, status, &view);
}
