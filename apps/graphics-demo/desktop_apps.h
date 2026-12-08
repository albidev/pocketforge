#ifndef PF_DESKTOP_APPS_H
#define PF_DESKTOP_APPS_H
#include "pf_launcher.h"

/* The desktop owns bytes (PF_REGISTRY_MAX_BYTES + 1) while the index is attached. */
void pf_desktop_attach_apps(pf_launcher *state, const char *path, unsigned char *bytes);
#endif
