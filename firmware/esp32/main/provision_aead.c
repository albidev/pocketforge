#include "provision_aead.h"
#include "mbedtls/gcm.h"
#include "mbedtls/platform_util.h"
#include <string.h>
int pf_provision_envelope_put(pf_provision_auth *s,uint32_t now,const pf_provision_crypto *key,const pf_vault_backend *vault,const char *ref,const unsigned char *cipher,size_t n,const unsigned char tag[16]){
    if(!s)return -1;
    unsigned char nonce[32];memcpy(nonce,s->nonce,sizeof nonce);
    int active=s->active==1&&(uint32_t)(now-s->started)<60000u;
    pf_provision_auth_clear(s);
    unsigned char plain[PF_VAULT_SECRET_MAX]={0};
    unsigned char aad[64]={0};
    int rc=-1;
    if(!active||!key||key->available!=1||!ref||!cipher||!tag||!n||n>sizeof plain)goto done;
    size_t len=0;while(len<16&&ref[len])len++;
    if(!len||len==16)goto done;
    memcpy(aad,"PF-VAULT-PUT-V1",16);
    memcpy(aad+16,nonce,32);
    memcpy(aad+48,ref,len);
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    int e=mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,key->key,256);
    if(!e)e=mbedtls_gcm_auth_decrypt(&g,n,nonce,12,aad,sizeof aad,tag,16,cipher,plain);
    mbedtls_gcm_free(&g);
    if(!e)rc=pf_vault_put(vault,1,ref,plain,n);
done:
    mbedtls_platform_zeroize(plain,sizeof plain);
    mbedtls_platform_zeroize(nonce,sizeof nonce);
    mbedtls_platform_zeroize(aad,sizeof aad);
    return rc;
}
