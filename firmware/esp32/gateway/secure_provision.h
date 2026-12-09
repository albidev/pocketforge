#ifndef PF_SECURE_PROVISION_H
#define PF_SECURE_PROVISION_H
#include "native_client.h"
/* Caller supplies a trusted, ephemeral 32-byte owner key; never persist it.
 * The key is consumed and wiped on every return. No automatic retry.
 * 0 saved, -1 refused, -2 outcome unknown. */
int pf_secure_provision_wifi(pf_client *,const char *,const char *,unsigned char key[32]);
#endif
