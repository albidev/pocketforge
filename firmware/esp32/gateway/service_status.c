#include "service_status.h"
pf_service_status pf_service_check(pf_client *c) {
    pf_service_status s={PF_UNKNOWN,PF_UNKNOWN,PF_UNKNOWN,PF_UNKNOWN};
    if(pf_client_hello(c)<0){s.gateway=PF_UNAVAILABLE;return s;}
    s.gateway=PF_AVAILABLE;
    int v=pf_client_status(c);
    if(v<0)return s;
    s.tailnet=v?PF_AVAILABLE:PF_UNAVAILABLE;
    if(!v)return s;
    v=pf_client_probe(c);
    if(v>=0)s.endpoint=v?PF_AVAILABLE:PF_UNAVAILABLE;
    return s;
}
