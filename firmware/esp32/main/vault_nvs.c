#include "vault_nvs.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_partition.h"
#include "sdkconfig.h"
#include "esp_flash_encrypt.h"
#include <string.h>
/* The default development build must remain unavailable.
 * No key generation, partition initialization or eFuse operations here.
 * Production activation requires a separately reviewed provisioning build. */
static int protected_initialized;
void pf_vault_nvs_set_initialized(int verified){protected_initialized=verified==1;}
static int protected_storage(void *ctx){
    (void)ctx;
#if defined(CONFIG_NVS_ENCRYPTION) && CONFIG_NVS_ENCRYPTION && defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
    if(!esp_flash_encryption_enabled())return 0;
    const esp_partition_t *keys=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS,NULL);
    nvs_sec_cfg_t cfg={0};
    if(!keys)return 0;
    esp_err_t rc=nvs_flash_read_security_cfg(keys,&cfg);
    volatile unsigned char *p=(volatile unsigned char *)&cfg;
    for(size_t i=0;i<sizeof cfg;i++)p[i]=0;
    return rc==ESP_OK&&protected_initialized==1;
#else
    return 0;
#endif
}
/* NVS keys have a 15-character limit. Reject longer references rather than
 * truncate or alias them. */
static int key_ok(const char *ref){return ref&&strlen(ref)>0&&strlen(ref)<=15;}
static int put(void *ctx,const char *ref,const unsigned char *secret,size_t n){
    if(!protected_storage(ctx)||!key_ok(ref)||!secret||!n||n>PF_VAULT_SECRET_MAX)return -1;
    nvs_handle_t h;
    if(nvs_open("pf_vault",NVS_READWRITE,&h)!=ESP_OK)return -1;
    esp_err_t e=nvs_set_blob(h,ref,secret,n);
    if(e==ESP_OK)e=nvs_commit(h);
    nvs_close(h);return e==ESP_OK?0:-1;
}
static int remove_ref(void *ctx,const char *ref){
    if(!protected_storage(ctx)||!key_ok(ref))return -1;
    nvs_handle_t h;
    if(nvs_open("pf_vault",NVS_READWRITE,&h)!=ESP_OK)return -1;
    esp_err_t e=nvs_erase_key(h,ref);
    if(e==ESP_ERR_NVS_NOT_FOUND)e=ESP_OK;
    if(e==ESP_OK)e=nvs_commit(h);
    nvs_close(h);return e==ESP_OK?0:-1;
}
const pf_vault_backend *pf_vault_nvs_backend(void){
    static const pf_vault_backend backend={NULL,protected_storage,put,remove_ref};
    return &backend;
}
