#include "vault.h"
#include "nvs.h"
#include <stdbool.h>
#include <string.h>
/* No production provisioning until hardware protection is independently verified.
 * Never initialize an unencrypted partition or generate keys here. */
static int protected_storage(void *ctx){
    (void)ctx;
    return 0;
}
static int put(void *ctx,const char *ref,const unsigned char *secret,size_t n){
    (void)ctx;(void)ref;(void)secret;(void)n;
    return -1;
}
static int remove_ref(void *ctx,const char *ref){
    (void)ctx;(void)ref;
    return -1;
}
const pf_vault_backend *pf_vault_nvs_backend(void){
    static const pf_vault_backend backend={NULL,protected_storage,put,remove_ref};
    return &backend;
}
