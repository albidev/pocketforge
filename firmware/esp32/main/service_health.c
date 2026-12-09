#include "service_health.h"
#include "service_tls.h"
#include "service_trust.h"
#include "tls_transport.h"
#include <stdlib.h>
const char *pf_service_health(microlink_t *ml,const pf_service_profile *p){
    if(!ml||!microlink_is_connected(ml))return "HEALTH OFFLINE\n";
    if(pf_service_validate(p)<0)return "ERR SERVICE\n";
    if(!pf_service_clock_ready())return "HEALTH CLOCK_REQUIRED\n";
    unsigned char *ca=malloc(8192);
    pf_service_tls *tls=malloc(sizeof *tls);
    pf_tls_transport transport={0};
    const char *result="HEALTH RESOURCE_ERROR\n";
    if(!ca||!tls)goto done;
    size_t n=0;
    if(pf_service_trust_load(ca,8192,&n)<0){result="HEALTH TRUST_REQUIRED\n";goto done;}
    if(pf_tls_transport_open(&transport,ml,microlink_parse_ip(p->ip),p->port)<0){result="HEALTH TCP_FAILED\n";goto done;}
    pf_service_tls_init(tls);
    result=pf_service_tls_connect(tls,p->host,ca,n,&transport,pf_tls_transport_send,pf_tls_transport_recv,pf_service_clock_ready())==0
        ?"HEALTH TLS_VERIFIED\n":"HEALTH TLS_FAILED\n";
    pf_service_tls_free(tls);
done:
    pf_tls_transport_close(&transport);
    free(tls);free(ca);return result;
}
