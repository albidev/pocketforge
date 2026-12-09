#ifndef PF_PROVISION_KEYS_H
#define PF_PROVISION_KEYS_H
#include "provision_crypto.h"
/* Load separately provisioned keys only from protected storage. */
int pf_provision_keys_load(pf_provision_crypto *auth,pf_provision_crypto *aead);
#endif
