#include "service_status.h"
#include <assert.h>
#include <string.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    int mode=*(int*)ctx;const char *v;
    if(!strcmp(cmd,"HELLO 1\n"))v=mode==0?"ERR":"OK 1";
    else if(!strcmp(cmd,"STATUS\n"))v=mode==1?"STATUS OFFLINE":"STATUS ONLINE";
    else if(!strcmp(cmd,"PROBE\n"))v=mode==2?"ERR UNREACHABLE":"PROBE TCP_OK";
    else return -1;
    size_t n=strlen(v);assert(n<cap);memcpy(r,v,n);return (int)n;
}
int main(void){
    for(int i=0;i<4;i++){
        pf_client c={exchange,&i,0,0};pf_service_status s=pf_service_check(&c);
        assert(s.service==PF_UNKNOWN);
        assert(s.gateway==(i?PF_AVAILABLE:PF_UNAVAILABLE));
        assert(s.tailnet==(i==0?PF_UNKNOWN:i==1?PF_UNAVAILABLE:PF_AVAILABLE));
        assert(s.endpoint==(i<2?PF_UNKNOWN:i==2?PF_UNAVAILABLE:PF_AVAILABLE));
    }
    return 0;
}
