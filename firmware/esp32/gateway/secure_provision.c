#include "secure_provision.h"
#include "device_proof.h"
#include "mbedtls/entropy.h"
#include "mbedtls/gcm.h"
#include "mbedtls/platform_util.h"
#include <stdio.h>
#include <string.h>
static int hexval(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static size_t printable(const char *s,size_t max){
    size_t n=0;if(!s)return 0;
    while(n<=max&&s[n]){if((unsigned char)s[n]<32||(unsigned char)s[n]>126)return 0;n++;}
    return n<=max?n:0;
}
static int expect(pf_client *c,const char *cmd,const char *want){
    char r[128];int n=c->exchange(c->ctx,cmd,r,sizeof r);
    return n==(int)strlen(want)&&!memcmp(r,want,(size_t)n);
}
int pf_secure_provision_wifi(pf_client *c,const char *ssid,const char *pass,unsigned char key[32]){
    unsigned char plain[96]={0},nonce[32]={0},aad[64]={0},cipher[112]={0};
    unsigned char client[32]={0},device[32]={0},proof[32]={0};
    char r[128]={0},cmd[129]={0};
    int rc=-1;unsigned nonzero=0;
    size_t sn=printable(ssid,32),pn=printable(pass,63);
    if(!key)goto done;
    for(unsigned i=0;i<32;i++)nonzero|=key[i];
    if(!nonzero||!sn||pn<8||!c||!c->ready||c->opened||!c->exchange)goto done;
    if(!expect(c,"CFG MODE\n","CFG PROTECTED")||!expect(c,"VAULT STATUS\n","VAULT PROTECTED"))goto uncertain;
    mbedtls_entropy_context entropy;mbedtls_entropy_init(&entropy);
    int random_rc=mbedtls_entropy_func(&entropy,client,sizeof client);
    mbedtls_entropy_free(&entropy);
    if(random_rc)goto uncertain;
    memcpy(cmd,"VAULT CHALLENGE2 ",17);
    for(unsigned i=0;i<32;i++)snprintf(cmd+17+2*i,3,"%02x",client[i]);
    cmd[81]='\n';cmd[82]=0;
    int n=c->exchange(c->ctx,cmd,r,sizeof r);
    if(n!=74||memcmp(r,"CHALLENGE ",10))goto uncertain;
    for(unsigned i=0;i<32;i++){
        int a=hexval(r[10+2*i]),b=hexval(r[11+2*i]);if(a<0||b<0)goto uncertain;
        device[i]=(unsigned char)(16*a+b);
    }
    n=c->exchange(c->ctx,"VAULT PROOF2\n",r,sizeof r);
    if(n!=70||memcmp(r,"PROOF ",6))goto uncertain;
    for(unsigned i=0;i<32;i++){
        int a=hexval(r[6+2*i]),b=hexval(r[7+2*i]);if(a<0||b<0)goto uncertain;
        proof[i]=(unsigned char)(16*a+b);
    }
    if(pf_device_verify(key,client,device,proof)||pf_device_iv(key,client,device,nonce))goto uncertain;
    memcpy(plain,ssid,sn);memcpy(plain+sn+1,pass,pn);
    size_t len=sn+1+pn;
    memcpy(aad,"PF-VAULT-PUT-V1",16);memcpy(aad+16,nonce,32);memcpy(aad+48,"wifi_config",11);
    mbedtls_gcm_context g;mbedtls_gcm_init(&g);
    int e=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,key,256);
    if(!e)e=mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,len,nonce,12,aad,64,plain,cipher,16,cipher+len);
    mbedtls_gcm_free(&g);
    if(e)goto uncertain;
    len+=16;
    snprintf(cmd,sizeof cmd,"VAULT BEGIN wifi_config %u\n",(unsigned)len);
    if(!expect(c,cmd,"OK VAULT"))goto uncertain;
    for(size_t off=0;off<len;off+=32){
        static const char hex[]="0123456789abcdef";
        int pos=snprintf(cmd,sizeof cmd,"VAULT DATA %u ",(unsigned)off);
        for(size_t i=off;i<len&&i<off+32;i++){cmd[pos++]=hex[cipher[i]>>4];cmd[pos++]=hex[cipher[i]&15];}
        cmd[pos++]='\n';cmd[pos]=0;
        if(!expect(c,cmd,"OK VAULT"))goto uncertain;
    }
    if(!expect(c,"VAULT SAVE\n","OK VAULT"))goto uncertain;
    rc=0;goto done;
uncertain:
    c->ready=0;rc=-2;
done:
    if(key)mbedtls_platform_zeroize(key,32);
    mbedtls_platform_zeroize(client,32);mbedtls_platform_zeroize(device,32);mbedtls_platform_zeroize(proof,32);
    mbedtls_platform_zeroize(plain,sizeof plain);mbedtls_platform_zeroize(cipher,sizeof cipher);
    mbedtls_platform_zeroize(nonce,sizeof nonce);mbedtls_platform_zeroize(aad,sizeof aad);
    mbedtls_platform_zeroize(cmd,sizeof cmd);mbedtls_platform_zeroize(r,sizeof r);
    return rc;
}
