#ifndef PF_LAUNCHER_APPS_H
#define PF_LAUNCHER_APPS_H
#include "pf_launcher.h"

void pf_apps_normalize(pf_launcher *state);
void pf_apps_input(pf_launcher *state, pf_action action);
void pf_apps_draw(pf_surface *surface, const pf_launcher *state);
#endif
