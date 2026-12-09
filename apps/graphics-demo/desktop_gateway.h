#ifndef PF_DESKTOP_GATEWAY_H
#define PF_DESKTOP_GATEWAY_H

#include "pf_launcher.h"

typedef struct pf_desktop_gateway pf_desktop_gateway;

/* UI-thread owner. The serial path is borrowed until close. NULL means offline. */
pf_desktop_gateway *pf_desktop_gateway_open(pf_launcher *state, const char *path,
                                           const char *protected_mode);
int pf_desktop_gateway_active(const pf_desktop_gateway *gateway, const pf_launcher *state);
void pf_desktop_gateway_input(pf_desktop_gateway *gateway, pf_launcher *state, pf_action action);
int pf_desktop_gateway_tick(pf_desktop_gateway *gateway, const pf_launcher *state, uint32_t now);
void pf_desktop_gateway_draw(const pf_desktop_gateway *gateway, const pf_launcher *state,
                            pf_surface *surface);
void pf_desktop_gateway_close(pf_desktop_gateway *gateway, pf_launcher *state);

#endif