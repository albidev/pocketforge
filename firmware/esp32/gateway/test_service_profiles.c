#include "service_profiles.h"
#include <assert.h>
#include <string.h>
int main(void){
    pf_service_profiles p={0};
    pf_service_profile e={.id="hermes",.name="Hermes",.host="hermes.example.ts.net",.ip="100.64.1.2",.path="/health",.credential_ref="hermes_token",.port=443};
    assert(!pf_service_validate(&e)&&pf_service_put(&p,&e)==0);
    e.port=8443;assert(pf_service_put(&p,&e)==0&&p.count==1);
    strcpy(e.ip,"192.168.1.1");assert(pf_service_validate(&e)<0);
    strcpy(e.ip,"100.127.255.255");assert(!pf_service_validate(&e));
    strcpy(e.path,"//evil.example");assert(pf_service_validate(&e)<0);
    strcpy(e.path,"/health?token=x");assert(pf_service_validate(&e)<0);
    assert(!pf_service_remove(&p,"hermes")&&!p.count);
    return 0;
}
