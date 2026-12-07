#ifndef PF_WIFI_ADAPTER_H
#define PF_WIFI_ADAPTER_H
#include "wifi_scan.h"
#include "pf_connected.h"
typedef struct { unsigned phase, count, next, polls; pf_connected_ap staged[PF_CONNECTED_AP_MAX]; } pf_wifi_adapter;
/* Call on a serialized I/O worker with exclusive ownership of client and menu.
 * Caller publishes snapshots to UI and schedules polls, never from draw. */
void pf_wifi_adapter_step(pf_wifi_adapter *a,pf_client *c,pf_connected_menu *m);
#endif
