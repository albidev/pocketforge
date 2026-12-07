#ifndef PF_PROVISION_H
#define PF_PROVISION_H
#include "native_client.h"
/* Worker only. 0 saved, -1 rejected, -2 transport/commit outcome unknown. */
int pf_provision_wifi(pf_client *c,const char *ssid,const char *password);
/* 0 acknowledged, -1 refused, -2 unknown; never automatically retry. */
int pf_provision_reboot(pf_client *c);
#endif
