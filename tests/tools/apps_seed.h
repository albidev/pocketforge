#ifndef PF_TEST_APPS_SEED_H
#define PF_TEST_APPS_SEED_H
#include "pf_launcher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Generate sorted PFA1 rows in memory. The last two claim the same manifest ID.
 * No generated package tree or large binary fixture is tracked. */
static size_t apps_seed(unsigned char *bytes, unsigned count, unsigned first)
{
    size_t size = 8u + count * PF_REGISTRY_RECORD_SIZE;
    memset(bytes, 0, size);
    memcpy(bytes, "PFA\1", 4);
    bytes[4] = (unsigned char)count;
    for (unsigned i = 0; i < count; ++i) {
        unsigned n = first + i;
        unsigned char *r = bytes + 8 + i * PF_REGISTRY_RECORD_SIZE;
        unsigned reason = n <= 20 ? n : 0;
        r[1] = reason == 20 ? PF_REASON_DUPLICATE : reason;
        snprintf((char *)r + 4, 256, "app.%03u", n);
        if (reason >= 4 && reason <= 17) {
            r[0] = PF_APP_INVALID;
            continue;
        }
        r[0] = reason == 18 ? PF_APP_ID_MISMATCH : reason >= 19 ? PF_APP_DUPLICATE :
            reason >= 2 ? PF_APP_INCOMPATIBLE : reason;
        r[2] = n ? 2 : 255;
        r[3] = n ? 0 : 1;
        strcpy((char *)r + 260, reason >= 18 ? (reason == 18 ? "other.id" : "shared.id") :
               (char *)r + 4);
        snprintf((char *)r + 389, 129, "Demo %03u", n);
        if (!n) {
            strcpy((char *)r + 389, "Démo 音 - An unusually long synthetic application title");
        }
        strcpy((char *)r + 518, "1.2.3");
        strcpy((char *)r + 583, "bin/demo");
    }
    return size;
}

static inline int apps_snap(pf_launcher *state, char letter)
{
    static unsigned char full[8 + 21 * PF_REGISTRY_RECORD_SIZE];
    static pf_registry full_view;
    static const unsigned char empty[] = "PFA\1\0\0\0";
    pf_registry view;
    pf_apps_status status;
    switch (letter) {
    case 'P':
        if (!full_view.data &&
            pf_registry_open(&full_view, full, apps_seed(full, 21, 0)) != PF_REGISTRY_OK) {
            abort();
        }
        view = full_view;
        status = PF_APPS_READY;
        break;
    case 'Z':
        if (pf_registry_open(&view, empty, sizeof empty) != PF_REGISTRY_OK) {
            abort();
        }
        status = PF_APPS_READY;
        break;
    case 'F':
        status = PF_APPS_UNAVAILABLE;
        break;
    case 'X':
        status = PF_APPS_INVALID;
        break;
    case 'N':
        status = PF_APPS_VERSION;
        break;
    default: return 0;
    }
    pf_launcher_set_registry(state, status, status == PF_APPS_READY ? &view : NULL);
    return 1;
}
#endif
