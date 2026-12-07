#include "vault_dispatch.h"
#include "provision_keys.h"
#include "provision_aead.h"
#include "provision_frame.h"
#include "vault_nvs.h"
#include <stdio.h>
#include <string.h>
static pf_provision_auth challenge;
static pf_provision_frame frame;
static pf_provision_crypto auth_key,aead_key;
static char reference[16];
static void reset(void){
    pf_provision_auth_clear(&challenge);pf_provision_frame_clear(&frame);
    pf_provision_crypto_clear(&auth_key);pf_provision_crypto_clear(&aead_key);
    memset(reference,0,sizeof reference);
}
const char *pf_vault_dispatch(const char *cmd,uint32_t now,int entropy_ready,int busy,char *out,size_t cap){
    const pf_vault_backend *v=pf_vault_nvs_backend();
    if(challenge.active&&(uint32_t)(now-challenge.started)>=60000u)reset();
    if(!strcmp(cmd,"VAULT STATUS"))return v->protected_storage(v->ctx)==1?"VAULT PROTECTED\n":"VAULT UNAVAILABLE\n";
    if(v->protected_storage(v->ctx)!=1){reset();return "ERR VAULT_DISABLED\n";}
    if(busy){reset();return "ERR BUSY\n";}
    if(!strcmp(cmd,"VAULT CANCEL")){reset();return "OK VAULT\n";}
    if(!strcmp(cmd,"VAULT CHALLENGE")){
        reset();
        if(!entropy_ready||cap<76||pf_provision_keys_load(&auth_key,&aead_key)<0)return "ERR VAULT_DISABLED\n";
        unsigned char nonce[32];
        if(pf_provision_challenge(&challenge,now,pf_provision_crypto_random,NULL,nonce)<0){reset();return "ERR VAULT\n";}
        memcpy(out,"CHALLENGE ",10);
        static const char hex[]="0123456789abcdef";
        for(unsigned i=0;i<32;i++){out[10+2*i]=hex[nonce[i]>>4];out[11+2*i]=hex[nonce[i]&15];}
        out[74]='\n';out[75]=0;return out;
    }
    if(!challenge.active)goto fail;
    if(!strncmp(cmd,"VAULT BEGIN ",12)){
        unsigned total;char ref[16],extra;
        if(frame.active||sscanf(cmd+12,"%15s %u %c",ref,&total,&extra)!=2||
           strspn(ref,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(ref)||
           pf_provision_frame_begin(&frame,now,total)<0)goto fail;
        strcpy(reference,ref);return "OK VAULT\n";
    }
    if(!strncmp(cmd,"VAULT DATA ",11)){
        unsigned offset;char hex[65],extra;
        if(sscanf(cmd+11,"%u %64s %c",&offset,hex,&extra)!=2||pf_provision_frame_append(&frame,now,offset,hex)<0)goto fail;
        return "OK VAULT\n";
    }
    if(!strcmp(cmd,"VAULT SAVE")){
        if(!pf_provision_frame_complete(&frame,now))goto fail;
        size_t n=frame.total-16;
        int rc=pf_provision_envelope_put(&challenge,now,&aead_key,v,reference,frame.bytes,n,frame.bytes+n);
        reset();return rc==0?"OK VAULT\n":rc==-2?"ERR VAULT_UNKNOWN\n":"ERR VAULT\n";
    }
fail:
    reset();return "ERR VAULT\n";
}
