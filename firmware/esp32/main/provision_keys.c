#include "provision_keys.h"
#include "vault_nvs.h"
#include "nvs.h"
#include <string.h>
int pf_provision_keys_load(pf_provision_crypto *auth,pf_provision_crypto *aead){
    if(!auth||!aead||auth==aead)return -1;
    pf_provision_crypto_clear(auth);pf_provision_crypto_clear(aead);
    const pf_vault_backend *v=pf_vault_nvs_backend();
    if(v->protected_storage(v->ctx)!=1)return -1;
    nvs_handle_t h;
    if(nvs_open("pf_bootstrap",NVS_READONLY,&h)!=ESP_OK)return -1;
    size_t an=sizeof auth->key,en=sizeof aead->key;
    esp_err_t a=nvs_get_blob(h,"auth_v1",auth->key,&an);
    esp_err_t e=nvs_get_blob(h,"aead_v1",aead->key,&en);
    nvs_close(h);
    unsigned az=0,ez=0;
    for(size_t i=0;i<sizeof auth->key;i++){az|=auth->key[i];ez|=aead->key[i];}
    if(a!=ESP_OK||e!=ESP_OK||an!=sizeof auth->key||en!=sizeof aead->key||!az||!ez||!memcmp(auth->key,aead->key,sizeof auth->key)){
        pf_provision_crypto_clear(auth);pf_provision_crypto_clear(aead);return -1;
    }
    auth->available=1;aead->available=1;return 0;
}
