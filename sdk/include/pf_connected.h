#ifndef PF_CONNECTED_H
#define PF_CONNECTED_H
#include "pf_graphics.h"
#include "pf_input.h"
typedef enum { PF_CONN_UNKNOWN, PF_CONN_DOWN, PF_CONN_UP } pf_conn_state;
typedef struct { pf_conn_state gateway, tailnet, endpoint, service; } pf_connected;
typedef struct { unsigned page, focus; } pf_connected_menu;
void pf_connected_menu_input(pf_connected_menu *menu, pf_action action);
void pf_connected_menu_draw(pf_surface *surface, const pf_connected_menu *menu, const pf_connected *state);
void pf_connected_draw(pf_surface *surface, const pf_connected *state);
#endif
