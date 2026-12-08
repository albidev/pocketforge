#ifndef PF_VAULT_NVS_H
#define PF_VAULT_NVS_H
#include "vault.h"
const pf_vault_backend *pf_vault_nvs_backend(void);
void pf_vault_nvs_set_initialized(int verified);
#endif
