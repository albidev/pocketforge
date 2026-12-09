#ifndef PF_PROVISION_CRYPTO_H
#define PF_PROVISION_CRYPTO_H
#include <stddef.h>
typedef struct {unsigned char key[32];int available;} pf_provision_crypto;
int pf_provision_crypto_random(void *,unsigned char *,size_t);
int pf_provision_crypto_verify(void *,const unsigned char *,size_t,const unsigned char *,size_t);
void pf_provision_crypto_clear(pf_provision_crypto *);
#endif
