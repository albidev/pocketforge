#ifndef PF_NETWORK_STATUS_H
#define PF_NETWORK_STATUS_H
#include "native_client.h"
typedef struct { int associated, ip_ready, tailnet; } pf_network_status;
int pf_network_status_get(pf_client *c,pf_network_status *out);
#endif
