#ifndef PF_PROVISION_AUTH_H
#define PF_PROVISION_AUTH_H
#include <stdint.h>
#include <stddef.h>
typedef struct {unsigned char nonce[32];uint32_t started;int active;} pf_provision_auth;
typedef int (*pf_provision_random)(void *,unsigned char *,size_t);
typedef int (*pf_provision_verify)(void *,const unsigned char *,size_t,const unsigned char *,size_t);
int pf_provision_challenge(pf_provision_auth *,uint32_t,pf_provision_random,void *,unsigned char out[32]);
int pf_provision_authenticate(pf_provision_auth *,uint32_t,pf_provision_verify,void *,const unsigned char tag[32]);
void pf_provision_auth_clear(pf_provision_auth *);
#endif
