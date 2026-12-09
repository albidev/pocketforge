#include "network_status.h"
#include <assert.h>
#include <string.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    assert(!strcmp(cmd,"NET STATUS\n"));
    if(!ctx)return -1;
    size_t n=strlen(ctx);assert(n<cap);memcpy(r,ctx,n);return (int)n;
}
int main(void){
    pf_client c={exchange,"NET 1 1 0",1,0};pf_network_status s;
    assert(!pf_network_status_get(&c,&s)&&s.associated==1&&s.ip_ready==1&&s.tailnet==0);
    c.ctx="NET 1 1 1";assert(!pf_network_status_get(&c,&s)&&s.tailnet==1);
    c.ctx="NET 0 1 1";assert(pf_network_status_get(&c,&s)<0&&s.tailnet==-1);
    c.ctx=NULL;assert(pf_network_status_get(&c,&s)<0&&!c.ready);
    return 0;
}
