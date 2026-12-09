#include "desktop_gateway.h"
#include "io_worker.h"
#include "serial_transport.h"
#ifdef PF_SECURE_CLIENT
#include "pf_owner_key.h"
#include "pf_text.h"
#endif
#include <stdlib.h>
#include <string.h>

struct pf_desktop_gateway {
    pf_serial_reconnect link;
    pf_client client;
    pf_io_worker worker;
    pf_connected_menu menu;
    pf_connected_menu snapshot;
    int pending, discard, operation;
    int polled;
    uint32_t last_poll;
#ifdef PF_SECURE_CLIENT
    int secure, owner_stage;
    pf_keyboard owner_editor;
    unsigned char owner_key[32];
#endif
};

static void wipe(void *ptr, size_t size)
{
    volatile unsigned char *p = ptr;
    while (size--) {
        *p++ = 0;
    }
}

pf_desktop_gateway *pf_desktop_gateway_open(pf_launcher *state, const char *path,
                                           const char *protected_mode)
{
    if (!path || !*path) {
        return NULL;
    }
    int secure = protected_mode && strcmp(protected_mode, "1") == 0;
    if (protected_mode && !secure && strcmp(protected_mode, "0") != 0) {
        return NULL;
    }
#ifndef PF_SECURE_CLIENT
    if (secure) {
        return NULL; /* Never silently fall back to lab provisioning. */
    }
#endif
    pf_desktop_gateway *g = calloc(1, sizeof *g);
    if (!g) {
        return NULL;
    }
    g->link = (pf_serial_reconnect){.serial = {.fd = -1, .failed = 1},
                                    .path = path, .timeout_ms = 1000};
    g->client = (pf_client){pf_serial_reconnect_exchange, &g->link, 0, 0};
#ifdef PF_SECURE_CLIENT
    g->secure = secure;
#endif
    if (pf_io_worker_init(&g->worker, &g->client) != 0) {
        free(g);
        return NULL;
    }
    state->connected_menu = &g->menu;
    return g;
}

int pf_desktop_gateway_active(const pf_desktop_gateway *g, const pf_launcher *state)
{
    return g && state->selected == PF_MODE_CONNECTED && state->opened;
}

static int live_page(unsigned page)
{
    return page == 1 || page == 2 || page == 3 || page == 5 || page == 6;
}

static int requested(const pf_connected_menu *m)
{
    return m->wifi_save_requested || m->wifi_reboot_requested || m->wifi_scan_requested ||
           m->profile_request > 1 || m->service_request || m->pairing_request;
}

static void clear_requests(pf_connected_menu *m)
{
    m->wifi_save_requested = 0;
    m->wifi_reboot_requested = 0;
    m->wifi_scan_requested = 0;
    m->profile_request = 0;
    m->service_request = 0;
    m->pairing_request = 0;
}

#ifdef PF_SECURE_CLIENT
static void owner_input(pf_desktop_gateway *g, pf_action action)
{
    pf_connected_menu *m = &g->menu;
    if (action == PF_BACK) {
        wipe(g->owner_key, sizeof g->owner_key);
        pf_keyboard_clear(&g->owner_editor);
        g->owner_stage = 0;
        m->wifi_save_requested = 0;
        m->wifi_save_result = -1;
        pf_keyboard_clear(&m->password);
    } else if (g->owner_stage <= 2) {
        pf_keyboard_input(&g->owner_editor, action);
        g->owner_editor.reveal = 0;
        if (g->owner_editor.result > 0) {
            if (pf_owner_decode_half(&g->owner_editor, g->owner_key + 16 * (g->owner_stage - 1))) {
                pf_keyboard_clear(&g->owner_editor);
                if (++g->owner_stage == 2) {
                    pf_keyboard_init(&g->owner_editor, 32, 1);
                }
            } else {
                g->owner_editor.result = 0;
            }
        }
    }
}
#endif

void pf_desktop_gateway_input(pf_desktop_gateway *g, pf_launcher *state, pf_action action)
{
    if (!pf_desktop_gateway_active(g, state)) {
        pf_launcher_input(state, action);
        return;
    }
#ifdef PF_SECURE_CLIENT
    if (g->owner_stage) {
        owner_input(g, action);
        return;
    }
#endif
    pf_connected_menu *m = &g->menu;
    if (live_page(m->page)) {
        /* Don't queue a second operation behind an explicit request. Navigation still works;
         * it abandons the view, not a command that the device may already have applied. */
        if (g->pending && g->operation &&
            (action == PF_ACCEPT || action == PF_SEARCH || action == PF_RIGHT)) {
            return;
        }
        if (g->pending) {
            g->discard = 1;
        }
        if (action == PF_BACK) {
            if (m->wifi_save_requested) {
                pf_keyboard_clear(&m->password);
            }
            clear_requests(m);
        }
    }
    pf_launcher_input(state, action);
    if (!state->opened) {
        wipe(m, sizeof *m);
    } else if (!m->page) {
        m->wifi_busy = 0;
        if (g->pending && g->operation) {
            /* Refresh targets before offering a new operation after an abandoned view. */
            m->profile_valid = 0;
            m->service_valid = 0;
        }
    }
}

int pf_desktop_gateway_tick(pf_desktop_gateway *g, const pf_launcher *state, uint32_t now)
{
    if (!g) {
        return 0;
    }
    int active = pf_desktop_gateway_active(g, state);
    pf_connected_menu *m = &g->menu;
    if (g->pending && pf_io_worker_take(&g->worker, &g->snapshot) == 1) {
        g->pending = 0;
        int apply = !g->discard && active && live_page(m->page);
        if (apply) {
            *m = g->snapshot;
        }
        wipe(&g->snapshot, sizeof g->snapshot);
        if (apply) {
            return 1;
        }
    }
    if (!active || g->pending || !live_page(m->page) || m->wifi_editor == 1 ||
        m->wifi_editor == 2 || m->profile_confirm || (m->service_mode && !m->service_request) ||
        (g->polled && now - g->last_poll < 250)) {
        return 0;
    }

    int accepted;
#ifdef PF_SECURE_CLIENT
    if (g->secure && m->wifi_save_requested) {
        if (!g->owner_stage) {
            g->owner_stage = 1;
            pf_keyboard_init(&g->owner_editor, 32, 1);
            return 1;
        }
        if (g->owner_stage != 3) {
            return 0;
        }
        accepted = pf_io_worker_submit_secure(&g->worker, m, g->owner_key);
        if (accepted == 1) {
            g->owner_stage = 0;
        }
    } else
#endif
    {
        accepted = pf_io_worker_submit(&g->worker, m);
    }
    if (accepted == 1) {
        g->operation = requested(m) || m->wifi_busy;
        g->pending = 1;
        g->discard = 0;
        g->polled = 1;
        g->last_poll = now;
        clear_requests(m);
        pf_keyboard_clear(&m->password);
    }
    return 0;
}

void pf_desktop_gateway_draw(const pf_desktop_gateway *g, const pf_launcher *state,
                            pf_surface *surface)
{
#ifdef PF_SECURE_CLIENT
    if (pf_desktop_gateway_active(g, state) && g->owner_stage && g->owner_stage <= 2) {
        pf_keyboard_draw(surface, &g->owner_editor);
        pf_text_draw(surface, 24, 80, g->owner_stage == 1 ? "OWNER KEY 1/2" : "OWNER KEY 2/2",
                     2, PF_COLOR_CONNECTED);
        return;
    }
#else
    (void)g;
#endif
    pf_launcher_draw(surface, state);
}

void pf_desktop_gateway_close(pf_desktop_gateway *g, pf_launcher *state)
{
    if (g) {
        state->connected_menu = NULL;
        pf_io_worker_destroy(&g->worker);
        pf_serial_close(&g->link.serial);
        wipe(g, sizeof *g);
        free(g);
    }
}