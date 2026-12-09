#include "service_trust.h"
#include "vault_nvs.h"
#include "nvs.h"
#include "esp_timer.h"
#include <sys/time.h>
static int accepted;
static time_t anchor;
static int64_t monotonic_anchor;
int pf_service_trust_load(unsigned char *out,size_t cap,size_t *n){
    if(!out||!cap||!n)return -1;
    *n=0;
    const pf_vault_backend *v=pf_vault_nvs_backend();
    if(v->protected_storage(v->ctx)!=1)return -1;
    nvs_handle_t h;
    if(nvs_open("pf_bootstrap",NVS_READONLY,&h)!=ESP_OK)return -1;
    size_t len=cap;
    esp_err_t e=nvs_get_blob(h,"service_ca_v1",out,&len);
    nvs_close(h);
    if(e!=ESP_OK||!len||len>cap)return -1;
    *n=len;return 0;
}
/* Caller must authenticate the time source independently of this TLS client. */
int pf_service_clock_accept(time_t epoch,int authenticated){
    accepted=0;
    if(authenticated!=1||epoch<1767225600LL||epoch>4102444800LL)return -1;
    struct timeval tv={.tv_sec=epoch,.tv_usec=0};
    if(settimeofday(&tv,NULL))return -1;
    anchor=epoch;monotonic_anchor=esp_timer_get_time();accepted=1;return 0;
}
int pf_service_clock_ready(void){
    if(!accepted)return 0;
    int64_t elapsed=esp_timer_get_time()-monotonic_anchor;
    if(elapsed<0||elapsed>86400000000LL)return 0;
    int64_t delta=(int64_t)time(NULL)-(int64_t)anchor-elapsed/1000000;
    return delta>=-5&&delta<=5;
}
