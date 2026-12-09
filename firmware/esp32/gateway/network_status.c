#include "network_status.h"
#include <string.h>
int pf_network_status_get(pf_client *c,pf_network_status *out){
    if(!out)return -1;
    *out=(pf_network_status){-1,-1,-1};
    if(!c||!c->ready||c->opened||!c->exchange)return -1;
    char r[32]={0};
    int n=c->exchange(c->ctx,"NET STATUS\n",r,sizeof r);
    if(n!=9||memcmp(r,"NET ",4)||r[5]!=' '||r[7]!=' '||
       (r[4]!='0'&&r[4]!='1')||(r[6]!='0'&&r[6]!='1')||(r[8]!='0'&&r[8]!='1')||
       r[6]>r[4]||r[8]>r[6]){
        if(n<0)c->ready=0;
        return -1;
    }
    *out=(pf_network_status){r[4]-'0',r[6]-'0',r[8]-'0'};
    return 0;
}
