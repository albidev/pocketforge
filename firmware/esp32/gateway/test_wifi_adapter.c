#include "wifi_adapter.h"
#include <assert.h>
#include <string.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    unsigned *n=ctx;const char *v;
    if(!strcmp(cmd,"SCAN START\n"))v="OK SCAN";
    else if(!strcmp(cmd,"SCAN STATUS\n"))v=(*n==1)?"SCAN BUSY":"SCAN 1";
    else if(!strcmp(cmd,"SCAN GET 0\n"))v="AP -42 3 486f6d65";
    else return -1;
    ++*n;size_t len=strlen(v);assert(len<cap);memcpy(r,v,len);return (int)len;
}
int main(void){
    unsigned n=0;pf_client c={exchange,&n,1,0};pf_wifi_adapter a={0};
    pf_connected_menu m={0};m.page=1;m.wifi_scan_requested=1;
    for(unsigned i=0;i<4;i++){pf_wifi_adapter_step(&a,&c,&m);assert(n==i+1);}
    assert(!m.wifi_busy&&m.wifi_count==1&&!strcmp(m.aps[0].ssid,"Home"));
    m.page=0;m.wifi_scan_requested=1;pf_wifi_adapter_step(&a,&c,&m);
    assert(n==4&&!m.wifi_scan_requested);
    return 0;
}
