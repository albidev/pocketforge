#include "wifi_scan.h"
#include <assert.h>
#include <string.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    (void)cmd;const char *v=*(const char **)ctx;size_t n=strlen(v);
    assert(n<cap);memcpy(r,v,n);return (int)n;
}
int main(void){
    const char *v="OK SCAN";pf_client c={exchange,&v,1,0};pf_wifi_ap ap;
    assert(!pf_wifi_scan_start(&c));
    v="SCAN BUSY";assert(pf_wifi_scan_status(&c)==-2);
    v="SCAN 12";assert(pf_wifi_scan_status(&c)==12);
    v="SCAN 13";assert(pf_wifi_scan_status(&c)==-1);
    v="AP -42 3 486f6d65";assert(!pf_wifi_scan_get(&c,0,&ap));
    assert(ap.length==4&&!strcmp((char*)ap.ssid,"Home")&&ap.rssi==-42&&ap.auth==3);
    v="AP -42 3 zz";assert(pf_wifi_scan_get(&c,0,&ap)<0);
    v="AP -42 3 00";assert(pf_wifi_scan_get(&c,0,&ap)<0);
    assert(pf_wifi_scan_get(&c,12,&ap)<0);
    c.opened=1;assert(pf_wifi_scan_start(&c)<0);
    return 0;
}
