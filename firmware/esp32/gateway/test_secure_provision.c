#include "secure_provision.h"
#include "device_proof.h"
#include "provision_aead.h"
#include "provision_frame.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {pf_provision_auth challenge;pf_provision_crypto key;pf_provision_frame frame;unsigned char proof[32];int writes,saves,fail;} fixture;
static int protected_storage(void *ctx){(void)ctx;return 1;}
static int put(void *ctx,const char *ref,const unsigned char *p,size_t n){
    fixture *f=ctx;assert(!strcmp(ref,"wifi_config"));
    assert(n==15&&!memcmp(p,"Home\0Example123",15));f->writes++;return 0;
}
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    fixture *f=ctx;const char *reply="OK VAULT";char challenge[75];
    assert(!strstr(cmd,"Example123"));
    if(!strcmp(cmd,"CFG MODE\n"))reply="CFG PROTECTED";
    else if(!strcmp(cmd,"VAULT STATUS\n"))reply="VAULT PROTECTED";
    else if(!strncmp(cmd,"VAULT CHALLENGE2 ",17)){
        unsigned char client[32],device[32];
        for(unsigned i=0;i<32;i++){unsigned x;assert(sscanf(cmd+17+2*i,"%2x",&x)==1);client[i]=(unsigned char)x;device[i]=(unsigned char)i;}
        assert(!pf_device_proof(f->key.key,client,device,f->proof));
        assert(!pf_device_iv(f->key.key,client,device,f->challenge.nonce));
        f->challenge.active=1;f->challenge.started=100;
        memcpy(challenge,"CHALLENGE ",10);
        for(unsigned i=0;i<32;i++){snprintf(challenge+10+2*i,3,"%02x",i);}
        reply=challenge;
    }else if(!strcmp(cmd,"VAULT PROOF2\n")){
        if(f->fail==2)f->proof[0]^=1;
        if(f->fail==3)return -1;
        memcpy(challenge,"PROOF ",6);for(unsigned i=0;i<32;i++)snprintf(challenge+6+2*i,3,"%02x",f->proof[i]);reply=challenge;
    }else if(!strncmp(cmd,"VAULT BEGIN wifi_config ",24)){
        assert(f->fail<2);
        unsigned total;assert(sscanf(cmd+24,"%u",&total)==1);
        assert(!pf_provision_frame_begin(&f->frame,100,total));
    }else if(!strncmp(cmd,"VAULT DATA ",11)){
        unsigned offset;char hex[65];assert(sscanf(cmd+11,"%u %64s",&offset,hex)==2);
        assert(!pf_provision_frame_append(&f->frame,101,offset,hex));
    }else if(!strcmp(cmd,"VAULT SAVE\n")){
        f->saves++;assert(pf_provision_frame_complete(&f->frame,102));
        pf_vault_backend v={f,protected_storage,put,NULL};
        size_t n=f->frame.total-16;
        int rc=pf_provision_envelope_put(&f->challenge,102,&f->key,&v,"wifi_config",f->frame.bytes,n,f->frame.bytes+n);
        assert(!rc);
        assert(pf_provision_envelope_put(&f->challenge,103,&f->key,&v,"wifi_config",f->frame.bytes,n,f->frame.bytes+n)==-1);
        if(f->fail)return -1;
    }else assert(0);
    size_t n=strlen(reply);assert(n<cap);memcpy(r,reply,n);return (int)n;
}
int main(void){
    for(int fail=0;fail<4;fail++){
        fixture f={0};f.fail=fail;f.key.available=1;memset(f.key.key,42,32);
        unsigned char key[32];memcpy(key,f.key.key,32);
        pf_client c={exchange,&f,1,0};
        assert(pf_secure_provision_wifi(&c,"Home","Example123",key)==(fail?-2:0));
        assert(f.writes==(fail<2)&&f.saves==(fail<2)&&c.ready==!fail);
        for(unsigned i=0;i<32;i++)assert(!key[i]);
    }
    return 0;
}
