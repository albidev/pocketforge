#ifndef PF_WIFI_SCAN_H
#define PF_WIFI_SCAN_H
#include "native_client.h"
typedef struct { unsigned char ssid[33]; unsigned length; int rssi; unsigned auth; } pf_wifi_ap;
int pf_wifi_scan_start(pf_client *c);
/* -1 error, -2 busy, 0..12 results */
int pf_wifi_scan_status(pf_client *c);
int pf_wifi_scan_get(pf_client *c,unsigned index,pf_wifi_ap *ap);
#endif
