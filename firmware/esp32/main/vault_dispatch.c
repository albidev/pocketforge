#include "vault_dispatch.h"
#include "../gateway/device_proof.h"
#include "provision_keys.h"
#include "provision_aead.h"
#include "provision_frame.h"
#include "vault_nvs.h"
#include "service_trust.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
#include <stdio.h>
#include <string.h>
extern const pf_vault_backend *pf_secure_wifi_backend(void);
static pf_provision_auth challenge;
static pf_provision_frame frame;
static pf_provision_crypto auth_key,aead_key;
static char reference[16];
static unsigned char proof[32];
static int authenticated_challenge;
static int hexval(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static void reset(void){
    pf_provision_auth_clear(&challenge);pf_provision_frame_clear(&frame);
    pf_provision_crypto_clear(&auth_key);pf_provision_crypto_clear(&aead_key);
    memset(reference,0,sizeof reference);
    mbedtls_platform_zeroize(proof,sizeof proof);authenticated_challenge=0;
}
void pf_vault_tick(uint32_t now,int busy){
    if(busy||(challenge.active&&(uint32_t)(now-challenge.started)>=60000u))reset();
}
const char *pf_vault_dispatch(const char *cmd,uint32_t now,int entropy_ready,int busy,char *out,size_t cap){
    const pf_vault_backend *v=pf_vault_nvs_backend();
    if(challenge.active&&(uint32_t)(now-challenge.started)>=60000u)reset();
    if(!strcmp(cmd,"VAULT STATUS"))return v->protected_storage(v->ctx)==1?"VAULT PROTECTED\n":"VAULT UNAVAILABLE\n";
    if(v->protected_storage(v->ctx)!=1){reset();return "ERR VAULT_DISABLED\n";}
    if(busy){reset();return "ERR BUSY\n";}
    if(!strcmp(cmd,"VAULT CANCEL")){reset();return "OK VAULT\n";}
    if(!strncmp(cmd,"VAULT CHALLENGE2 ",17)){
        reset();
        unsigned char client[32]={0},device[32]={0};
        if(!entropy_ready||cap<76||strlen(cmd+17)!=64||pf_provision_keys_load(&auth_key,&aead_key)<0)goto fail;
        for(unsigned i=0;i<32;i++){
            int a=hexval(cmd[17+2*i]),b=hexval(cmd[18+2*i]);
            if(a<0||b<0)goto fail;
            client[i]=(unsigned char)(16*a+b);
        }
        if(pf_provision_challenge(&challenge,now,pf_provision_crypto_random,NULL,device)<0||
           pf_device_proof(aead_key.key,client,device,proof)||
           pf_device_iv(aead_key.key,client,device,challenge.nonce))goto fail;
        authenticated_challenge=1;
        memcpy(out,"CHALLENGE ",10);
        static const char hex[]="0123456789abcdef";
        for(unsigned i=0;i<32;i++){out[10+2*i]=hex[device[i]>>4];out[11+2*i]=hex[device[i]&15];}
        out[74]='\n';out[75]=0;return out;
    }
    if(!strcmp(cmd,"VAULT PROOF2")){
        if(!challenge.active||!authenticated_challenge||frame.active||cap<72)goto fail;
        memcpy(out,"PROOF ",6);
        static const char hex[]="0123456789abcdef";
        for(unsigned i=0;i<32;i++){out[6+2*i]=hex[proof[i]>>4];out[7+2*i]=hex[proof[i]&15];}
        out[70]='\n';out[71]=0;return out;
    }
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
    if(!strncmp(cmd,"VAULT TIME ",11)){
        char epoch[11],tag[65],extra;
        if(authenticated_challenge||frame.active||sscanf(cmd+11,"%10s %64s %c",epoch,tag,&extra)!=2||
           strlen(epoch)!=10||strspn(epoch,"0123456789")!=10||
           strlen(tag)!=64||strspn(tag,"0123456789abcdef")!=64)goto fail;
        unsigned char msg[58],expected[32]={0},received[32];
        memcpy(msg,"PF-CLOCK-SYNC-V1",16);
        memcpy(msg+16,challenge.nonce,32);memcpy(msg+48,epoch,10);
        for(unsigned i=0;i<32;i++){
            unsigned a=tag[2*i],b=tag[2*i+1];
            received[i]=(unsigned char)((a<='9'?a-'0':a-'a'+10)*16+(b<='9'?b-'0':b-'a'+10));
        }
        const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
        int rc=md?mbedtls_md_hmac(md,auth_key.key,sizeof auth_key.key,msg,sizeof msg,expected):-1;
        volatile unsigned diff=0;
        for(unsigned i=0;i<32;i++)diff|=expected[i]^received[i];
        mbedtls_platform_zeroize(expected,sizeof expected);
        reset();
        if(rc||diff)return "ERR VAULT\n";
        int64_t seconds=0;
        for(unsigned i=0;i<10;i++)seconds=seconds*10+epoch[i]-'0';
        if((int64_t)(time_t)seconds!=seconds||pf_service_clock_accept((time_t)seconds,1))return "ERR CLOCK\n";
        return "OK CLOCK\n";
    }
    if(!strncmp(cmd,"VAULT BEGIN ",12)){
        unsigned total;char ref[16],extra;
        if(!authenticated_challenge||frame.active||sscanf(cmd+12,"%15s %u %c",ref,&total,&extra)!=2||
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
        const pf_vault_backend *target=!strcmp(reference,"wifi_config")?pf_secure_wifi_backend():v;
        int rc=pf_provision_envelope_put(&challenge,now,&aead_key,target,reference,frame.bytes,n,frame.bytes+n);
        reset();return rc==0?"OK VAULT\n":rc==-2?"ERR VAULT_UNKNOWN\n":"ERR VAULT\n";
    }
fail:
    reset();return "ERR VAULT\n";
}
