#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif
#include "../apps/graphics-demo/desktop_gateway.h"

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "desktop gateway:%d: %s\n", __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

static void test_opt_in_and_policy(void)
{
    pf_launcher state = {.selected = PF_MODE_CONNECTED};
    CHECK(!pf_desktop_gateway_open(&state, NULL, NULL));
    CHECK(!pf_desktop_gateway_open(&state, "", "0"));
    CHECK(!pf_desktop_gateway_open(&state, "unused", "unknown"));
#ifndef PF_SECURE_CLIENT
    CHECK(!pf_desktop_gateway_open(&state, "unused", "1"));
#endif
    CHECK(!state.connected_menu);
    pf_desktop_gateway_input(NULL, &state, PF_ACCEPT);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_MODE);
    pf_desktop_gateway_input(NULL, &state, PF_BACK);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_HOME);
}

static void test_pending_serial_leaves_navigation_responsive(void)
{
    int master, slave;
    char path[128];
    CHECK(openpty(&master, &slave, path, NULL, NULL) == 0);
    pf_launcher state = {.selected = PF_MODE_CONNECTED};
    pf_desktop_gateway *gateway = pf_desktop_gateway_open(&state, path, NULL);
    CHECK(gateway && state.connected_menu);
    struct pollfd serial = {.fd = master, .events = POLLIN};
    pf_desktop_gateway_tick(gateway, &state, 0);
    CHECK(poll(&serial, 1, 0) == 0);

    /* Leave a real serial handshake unanswered while the UI switches to Developer. */
    pf_desktop_gateway_input(gateway, &state, PF_ACCEPT);
    for (unsigned i = 0; i < 4; i++) {
        pf_desktop_gateway_input(gateway, &state, PF_DOWN);
    }
    pf_desktop_gateway_input(gateway, &state, PF_ACCEPT);
    CHECK(state.connected_menu->page == 5);
    char command[8] = {0};
    size_t bytes = 0;
    for (unsigned n = 0; bytes < sizeof command && n < 20; n++) {
        pf_desktop_gateway_tick(gateway, &state, n);
        int ready = poll(&serial, 1, 20);
        CHECK(ready >= 0);
        if (ready == 1) {
            ssize_t count = read(master, command + bytes, sizeof command - bytes);
            CHECK(count > 0);
            bytes += (size_t)count;
        }
    }
    CHECK(bytes == sizeof command && memcmp(command, "HELLO 1\n", bytes) == 0);
    pf_desktop_gateway_input(gateway, &state, PF_BACK);
    CHECK(state.opened && state.connected_menu->page == 0);
    pf_desktop_gateway_input(gateway, &state, PF_BACK);
    pf_desktop_gateway_input(gateway, &state, PF_LEFT);
    pf_desktop_gateway_input(gateway, &state, PF_ACCEPT);
    CHECK(state.opened && state.selected == PF_MODE_DEVELOPER);

    CHECK(close(master) == 0 && close(slave) == 0);
    pf_desktop_gateway_close(gateway, &state);
    CHECK(!state.connected_menu && state.selected == PF_MODE_DEVELOPER);
}

int main(void)
{
    test_opt_in_and_policy();
    test_pending_serial_leaves_navigation_responsive();
    puts("desktop-gateway: opt-in, protected policy, disconnected serial and navigation OK");
    return 0;
}
