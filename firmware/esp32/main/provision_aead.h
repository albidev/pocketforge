#ifndef PF_PROVISION_AEAD_H
#define PF_PROVISION_AEAD_H
#include "provision_crypto.h"
#include "provision_auth.h"
#include "vault.h"
/* Separate AEAD key, never reuse the HMAC authentication key.
 * Challenge is consumed on every attempt. No plaintext output. */
int pf_provision_envelope_put(pf_provision_auth *,uint32_t,const pf_provision_crypto *,const pf_vault_backend *,const char *,const unsigned char *,size_t,const unsigned char tag[16]);
#endif
