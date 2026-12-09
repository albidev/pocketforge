#ifndef PF_VAULT_SESSION_H
#define PF_VAULT_SESSION_H
#include <stdint.h>
#include "vault.h"
typedef struct {uint32_t started; unsigned active;} pf_vault_session;
/* Caller must independently authenticate the provisioning channel. */
int pf_vault_session_begin(pf_vault_session *,uint32_t now,int authenticated);
void pf_vault_session_end(pf_vault_session *);
int pf_vault_session_put(pf_vault_session *,uint32_t now,const pf_vault_backend *,const char *,unsigned char *,size_t);
int pf_vault_session_remove(pf_vault_session *,uint32_t now,const pf_vault_backend *,const char *);
#endif
