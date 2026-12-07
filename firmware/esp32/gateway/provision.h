#ifndef PF_PROVISION_H
#define PF_PROVISION_H
#include "native_client.h"
/* Worker only. 0 saved, -1 rejected, -2 transport/commit outcome unknown. */
int pf_provision_wifi(pf_client *c,const char *ssid,const char *password);
#endif
