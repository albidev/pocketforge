#ifndef PF_DEVICE_PROOF_H
#define PF_DEVICE_PROOF_H
#include <string.h>
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
static inline int pf_device_derive(const unsigned char key[32],const char *domain,
 const unsigned char client[32],const unsigned char device[32],unsigned char out[32]){
    unsigned char sub[32]={0},transcript[64];
    const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    memcpy(transcript,client,32);memcpy(transcript+32,device,32);
    int rc=md?mbedtls_md_hmac(md,key,32,(const unsigned char *)domain,strlen(domain),sub):-1;
    if(!rc)rc=mbedtls_md_hmac(md,sub,32,transcript,sizeof transcript,out);
    if(rc)mbedtls_platform_zeroize(out,32);
    mbedtls_platform_zeroize(sub,sizeof sub);
    mbedtls_platform_zeroize(transcript,sizeof transcript);
    return rc;
}
static inline int pf_device_proof(const unsigned char key[32],const unsigned char client[32],const unsigned char device[32],unsigned char out[32]){
    return pf_device_derive(key,"PF-DEVICE-PROOF-V2",client,device,out);
}
static inline int pf_device_iv(const unsigned char key[32],const unsigned char client[32],const unsigned char device[32],unsigned char out[32]){
    return pf_device_derive(key,"PF-DEVICE-IV-V2",client,device,out);
}
static inline int pf_device_verify(const unsigned char key[32],const unsigned char client[32],const unsigned char device[32],const unsigned char proof[32]){
    unsigned char expected[32]={0};volatile unsigned diff=0;
    int rc=pf_device_proof(key,client,device,expected);
    for(unsigned i=0;i<32;i++)diff|=expected[i]^proof[i];
    mbedtls_platform_zeroize(expected,sizeof expected);
    return rc||diff?-1:0;
}
#endif
