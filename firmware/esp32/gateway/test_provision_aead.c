#include "provision_aead.h"
#include "mbedtls/gcm.h"
#include <assert.h>
#include <string.h>
static int writes;
static int protected_storage(void *ctx){(void)ctx;return 1;}
static int put(void *ctx,const char *ref,const unsigned char *p,size_t n){
    (void)ctx;assert(!strcmp(ref,"hermes"));assert(n==6&&!memcmp(p,"secret",6));writes++;return 0;
}
static void arm(pf_provision_auth *s,const unsigned char *nonce){
    memset(s,0,sizeof *s);memcpy(s->nonce,nonce,32);s->active=1;s->started=100;
}
int main(void){
    pf_provision_crypto key={0};key.available=1;
    unsigned char nonce[32],aad[64]={0},cipher[6],tag[16];
    for(unsigned i=0;i<32;i++){key.key[i]=(unsigned char)i;nonce[i]=(unsigned char)(i+32);}
    memcpy(aad,"PF-VAULT-PUT-V1",16);memcpy(aad+16,nonce,32);memcpy(aad+48,"hermes",6);
    mbedtls_gcm_context g;mbedtls_gcm_init(&g);
    assert(!mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,key.key,256));
    assert(!mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,6,nonce,12,aad,64,(const unsigned char*)"secret",cipher,16,tag));
    mbedtls_gcm_free(&g);
    pf_vault_backend v={NULL,protected_storage,put,NULL};pf_provision_auth s;
    arm(&s,nonce);
    assert(!pf_provision_envelope_put(&s,101,&key,&v,"hermes",cipher,6,tag)&&writes==1);
    assert(pf_provision_envelope_put(&s,102,&key,&v,"hermes",cipher,6,tag)<0&&writes==1);
    arm(&s,nonce);tag[0]^=1;
    assert(pf_provision_envelope_put(&s,101,&key,&v,"hermes",cipher,6,tag)<0&&!s.active&&writes==1);
    tag[0]^=1;arm(&s,nonce);
    assert(pf_provision_envelope_put(&s,101,&key,&v,"other",cipher,6,tag)<0&&writes==1);
    arm(&s,nonce);
    assert(pf_provision_envelope_put(&s,60100,&key,&v,"hermes",cipher,6,tag)<0&&writes==1);
    return 0;
}
