#ifndef PF_NATIVE_LAUNCHER_APP_H
#define PF_NATIVE_LAUNCHER_APP_H

#include "pf_app.h"
#include "pf_launcher.h"

#define PF_NATIVE_MATCH_CAP 16384u
#define PF_NATIVE_WIDTH 640
#define PF_NATIVE_HEIGHT 480

typedef struct {
    pf_launcher launcher;
    pf_catalog catalog;
    uint32_t matches[PF_NATIVE_MATCH_CAP];
    int catalog_ready;
#ifdef PF_NATIVE_CURRENT_SDK
    pf_connected_menu connected;
#endif
} pf_native_launcher;

int pf_native_launcher_open(
    pf_native_launcher *state,
    const char *catalog_path);

void pf_native_launcher_close(
    pf_native_launcher *state);

extern const pf_app pf_native_launcher_app;

#endif
