#ifndef PF_CONNECTED_H
#define PF_CONNECTED_H
#include "pf_graphics.h"
typedef enum { PF_CONN_UNKNOWN, PF_CONN_DOWN, PF_CONN_UP } pf_conn_state;
typedef struct { pf_conn_state gateway, tailnet, endpoint, service; } pf_connected;
void pf_connected_draw(pf_surface *surface, const pf_connected *state);
#endif
