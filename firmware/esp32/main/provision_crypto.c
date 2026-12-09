#include "provision_crypto.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
int pf_provision_crypto_random(void *ctx,unsigned char *out,size_t n){
    (void)ctx;
    /* Caller must ensure Wi-Fi or another supported entropy source is active. */
    if(!out||n!=32)return -1;
    esp_fill_random(out,n);return 0;
}
int pf_provision_crypto_verify(void *ctx,const unsigned char *msg,size_t n,const unsigned char *tag,size_t tag_n){
    pf_provision_crypto *c=ctx;
    if(!c||c->available!=1||!msg||n!=48||!tag||tag_n!=32)return 0;
    unsigned char expected[32]={0};
    const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    int rc=md?mbedtls_md_hmac(md,c->key,sizeof c->key,msg,n,expected):-1;
    volatile unsigned diff=0;
    for(size_t i=0;i<32;i++)diff|=(unsigned)(expected[i]^tag[i]);
    mbedtls_platform_zeroize(expected,sizeof expected);
    return rc==0&&diff==0;
}
void pf_provision_crypto_clear(pf_provision_crypto *c){
    if(c)mbedtls_platform_zeroize(c,sizeof *c);
}
