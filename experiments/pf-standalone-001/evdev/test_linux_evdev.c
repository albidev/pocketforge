#include "linux_evdev.h"

#include <linux/input.h>
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static void emit(int fd, unsigned type,
                 unsigned code, int value)
{
    struct input_event event = {0};

    event.type = type;
    event.code = code;
    event.value = value;

    assert(write(fd, &event, sizeof event)
           == (ssize_t)sizeof event);
}

static void report(int fd)
{
    emit(fd, EV_SYN, SYN_REPORT, 0);
}

int main(void)
{
    pf_linux_evdev device = PF_LINUX_EVDEV_INIT;

    const pf_ev_binding map[] = {
        {BTN_SOUTH, 1u << 13},
        {BTN_EAST, 1u << 14}
    };

    int action = -99;

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ERROR);

    puts("[PASS] Detached polling rejected");

    assert(pf_linux_evdev_open(
        &device, "/nonexistent-pf-evdev", map, 2) < 0);

    assert(device.fd == -1);

    puts("[PASS] Missing device rejected");

    assert(pf_linux_evdev_open(
        &device, "/dev/null", map, 2) < 0);

    assert(device.fd == -1);

    puts("[PASS] Non-evdev device rejected");

    int fds[2];
    assert(pipe(fds) == 0);

    assert(fcntl(fds[0], F_SETFL, O_NONBLOCK) == 0);

    device.fd = fds[0];
    device.count = 2;
    device.bindings[0] = map[0];
    device.bindings[1] = map[1];

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    assert(action == -99);

    puts("[PASS] Empty non-blocking read");

    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    emit(fds[1], EV_KEY, BTN_SOUTH, 1);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ACTION);

    assert(action == 4);

    puts("[PASS] Complete report dispatch");

    emit(fds[1], EV_KEY, BTN_SOUTH, 2);
    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    puts("[PASS] Autorepeat suppression");

    emit(fds[1], EV_KEY, BTN_SOUTH, 0);
    report(fds[1]);

    emit(fds[1], EV_KEY, BTN_EAST, 1);
    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ACTION);

    assert(action == 5);

    puts("[PASS] Release and subsequent action");

    emit(fds[1], EV_SYN, SYN_DROPPED, 0);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    assert(!device.navigation.nav.armed);

    puts("[PASS] Dropped event disarms navigation");

    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ERROR);

    puts("[PASS] Failed resynchronization rejected");

    assert(pf_linux_evdev_close(&device) == 0);
    assert(close(fds[1]) == 0);

    assert(pipe(fds) == 0);
    device.fd = fds[0];

    assert(write(fds[1], "x", 1) == 1);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ERROR);

    assert(errno == EIO);

    puts("[PASS] Partial event rejected");

    assert(close(fds[1]) == 0);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_END);

    puts("[PASS] EOF detection");

    assert(pf_linux_evdev_close(&device) == 0);
    assert(pf_linux_evdev_close(&device) == 0);
    assert(device.fd == -1);

    puts("[PASS] Idempotent cleanup");


    assert(pipe(fds) == 0);
    assert(fcntl(fds[0], F_SETFL, O_NONBLOCK) == 0);

    device.fd = fds[0];
    device.count = 2;
    device.bindings[0] = map[0];
    device.bindings[1] = map[1];

    action = -99;

    report(fds[1]);

    for (unsigned i = 0; i < 63; ++i)
        emit(fds[1], EV_KEY, BTN_SOUTH, 2);

    emit(fds[1], EV_KEY, BTN_SOUTH, 1);
    report(fds[1]);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_IDLE);

    assert(action == -99);

    assert(pf_linux_evdev_poll(&device, &action)
           == PF_EVDEV_ACTION);

    assert(action == 4);

    puts("[PASS] Polling budget and deferred dispatch");

    assert(pf_linux_evdev_open(
        &device, "/dev/null", map, 2) < 0);

    assert(errno == EBUSY);
    assert(device.fd == fds[0]);

    puts("[PASS] Active device cannot be reopened");

    assert(pf_linux_evdev_close(&device) == 0);
    assert(close(fds[1]) == 0);

    const pf_ev_binding invalid[] = {
        {BTN_SOUTH, 1u << 1}
    };

    assert(pf_linux_evdev_open(
        &device, "/dev/null", invalid, 1) < 0);

    assert(errno == EINVAL);
    assert(device.fd == -1);

    puts("[PASS] Unsupported native bit rejected");

    puts("[PASS] EV06 adapter regression 15/15");

    return 0;
}
