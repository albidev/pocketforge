#include "provision_auth.h"
#include <string.h>
void pf_provision_auth_clear(pf_provision_auth *s){
    if(s){volatile unsigned char *p=(volatile unsigned char*)s;for(size_t i=0;i<sizeof *s;i++)p[i]=0;}
}
int pf_provision_challenge(pf_provision_auth *s,uint32_t now,pf_provision_random random,void *ctx,unsigned char out[32]){
    if(!s||!out)return -1;
    pf_provision_auth_clear(s);memset(out,0,32);
    if(!random||random(ctx,s->nonce,32)!=0){pf_provision_auth_clear(s);return -1;}
    s->started=now;s->active=1;memcpy(out,s->nonce,32);return 0;
}
int pf_provision_authenticate(pf_provision_auth *s,uint32_t now,pf_provision_verify verify,void *ctx,const unsigned char tag[32]){
    if(!s)return -1;
    unsigned char message[48]="PF-VAULT-AUTH-V1";
    memcpy(message+16,s->nonce,32);
    int valid=s->active==1&&(uint32_t)(now-s->started)<60000u;
    pf_provision_auth_clear(s);
    int rc=valid&&verify&&tag&&verify(ctx,message,sizeof message,tag,32)==1?0:-1;
    volatile unsigned char *p=message;for(size_t i=0;i<sizeof message;i++)p[i]=0;
    return rc;
}
