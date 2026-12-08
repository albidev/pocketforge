#ifndef PF_VAULT_DISPATCH_H
#define PF_VAULT_DISPATCH_H
#include <stdint.h>
#include <stddef.h>
const char *pf_vault_dispatch(const char *cmd,uint32_t now,int entropy_ready,int busy,char *out,size_t cap);
void pf_vault_tick(uint32_t now,int busy);
#endif
