#define _POSIX_C_SOURCE 200809L

#include "linux_evdev.h"

#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>

#define PF_NATIVE_ALLOWED UINT32_C(0x1fff9)
#define KEY_BYTES ((KEY_MAX + 8u) / 8u)

static int bit_set(
    const unsigned char *bits,
    unsigned code)
{
    return !!(bits[code / 8u] &
              (1u << (code % 8u)));
}

static int read_state(pf_linux_evdev *device)
{
    unsigned char keys[KEY_BYTES] = {0};
    uint32_t state = 0;

    if (ioctl(device->fd,
              EVIOCGKEY(sizeof keys), keys) < 0)
        return -1;

    for (unsigned i = 0; i < device->count; ++i) {
        if (bit_set(keys, device->bindings[i].code))
            state |= device->bindings[i].mask;
    }

    pf_ev_navigation_resync(
        &device->navigation, state);

    return 0;
}

int pf_linux_evdev_open(
    pf_linux_evdev *device,
    const char *path,
    const pf_ev_binding *bindings,
    unsigned count)
{
    if (!device || !path ||
        !pf_ev_map_validate(bindings, count,
                            PF_NATIVE_ALLOWED)) {
        errno = EINVAL;
        return -1;
    }

    if (device->fd != -1) {
        errno = EBUSY;
        return -1;
    }

    int fd = open(path,
                  O_RDONLY | O_NONBLOCK | O_CLOEXEC);

    if (fd < 0)
        return -1;

    unsigned char supported[KEY_BYTES] = {0};

    if (ioctl(fd, EVIOCGBIT(EV_KEY,
                           sizeof supported),
              supported) < 0)
        goto fail;

    for (unsigned i = 0; i < count; ++i) {
        if (bindings[i].code > KEY_MAX ||
            !bit_set(supported, bindings[i].code)) {
            errno = ENOTSUP;
            goto fail;
        }
    }

    device->fd = fd;
    device->count = count;

    memcpy(device->bindings, bindings,
           count * sizeof(*bindings));

    device->navigation = (pf_ev_navigation){0};

    if (read_state(device) < 0)
        goto fail;

    return 0;

fail:
    {
        int saved = errno;
        close(fd);
        *device = (pf_linux_evdev)
            PF_LINUX_EVDEV_INIT;
        errno = saved;
        return -1;
    }
}

int pf_linux_evdev_close(pf_linux_evdev *device)
{
    if (!device) {
        errno = EINVAL;
        return -1;
    }

    int fd = device->fd;

    *device = (pf_linux_evdev)
        PF_LINUX_EVDEV_INIT;

    return fd >= 0 ? close(fd) : 0;
}

pf_evdev_result pf_linux_evdev_poll(
    pf_linux_evdev *device,
    int *action)
{
    if (!device || !action || device->fd < 0) {
        errno = EINVAL;
        return PF_EVDEV_ERROR;
    }

    /* Bound work per poll to preserve runtime responsiveness. */
    for (unsigned i = 0; i < 64; ++i) {
        struct input_event event;

        ssize_t n = read(device->fd,
                         &event, sizeof event);

        if (n < 0) {
            if (errno == EINTR)
                continue;

            if (errno == EAGAIN ||
                errno == EWOULDBLOCK)
                return PF_EVDEV_IDLE;

            device->navigation.nav =
                (struct pf_nav){0};

            if (errno == ENODEV)
                return PF_EVDEV_END;

            return PF_EVDEV_ERROR;
        }

        if (n == 0) {
            device->navigation.nav =
                (struct pf_nav){0};
            return PF_EVDEV_END;
        }

        if (n != (ssize_t)sizeof event) {
            device->navigation.nav =
                (struct pf_nav){0};
            errno = EIO;
            return PF_EVDEV_ERROR;
        }

        pf_ev_result result = pf_ev_feed(
            &device->navigation.decoder,
            device->bindings,
            device->count,
            event.type,
            event.code,
            event.value);

        int next = pf_ev_navigation_step(
            &device->navigation, result);

        if (result == PF_EV_ERROR) {
            errno = EINVAL;
            return PF_EVDEV_ERROR;
        }

        if (result == PF_EV_RESYNC) {
            if (read_state(device) < 0)
                return errno == ENODEV
                    ? PF_EVDEV_END
                    : PF_EVDEV_ERROR;

            /*
             * Suppress actions during recovery.
             * A subsequent neutral report must rearm.
             */
            device->navigation.nav =
                (struct pf_nav){0};

            return PF_EVDEV_IDLE;
        }

        if (next != PF_NAV_NONE) {
            *action = next;
            return PF_EVDEV_ACTION;
        }
    }

    return PF_EVDEV_IDLE;
}
