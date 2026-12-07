#include "pairing.h"
#include <assert.h>
#include <string.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    assert(!strcmp(cmd,"AUTH\n"));if(!ctx)return -1;
    size_t n=strlen(ctx);assert(n<cap);memcpy(r,ctx,n);return (int)n;
}
int main(void){
    char url[PF_PAIRING_URL_CAP];pf_client c={exchange,"AUTH https://login.tailscale.com/a/example",1,0};
    assert(!pf_pairing_url(&c,url)&&!strcmp(url,"https://login.tailscale.com/a/example"));
    c.ctx="AUTH https://login.tailscale.com.evil.example/a";assert(pf_pairing_url(&c,url)==-1&&!url[0]);
    c.ctx="ERR AUTH_UNAVAILABLE";assert(pf_pairing_url(&c,url)==-1&&!url[0]);
    c.ctx=NULL;assert(pf_pairing_url(&c,url)==-2&&!c.ready&&!url[0]);
    return 0;
}
