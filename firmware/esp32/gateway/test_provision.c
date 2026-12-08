#include "provision.h"
#include <assert.h>
#include <string.h>
typedef struct { unsigned step,fail; } mock;
static int protected_exchange(void *ctx,const char *cmd,char *r,size_t cap){
    (void)ctx;assert(!strcmp(cmd,"CFG MODE\n")&&cap>=13);memcpy(r,"CFG PROTECTED",13);return 13;
}
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    mock *m=ctx;if(!strcmp(cmd,"CFG MODE\n")){assert(cap>=15);memcpy(r,"CFG DEVELOPMENT",15);return 15;}unsigned i=++m->step;
    const char *expected[]={"CFG CANCEL\n","CFG SSID Home\n","CFG PASS Example123\n","CFG SAVE\n"};
    if(i<=4&&!(m->fail&&i==m->fail+1))assert(!strcmp(cmd,expected[i-1]));
    else assert(!strcmp(cmd,"CFG CANCEL\n"));
    const char *v=i==m->fail?"ERR CONFIG":i==4&&!m->fail?"OK REBOOT_REQUIRED":"OK CONFIG";
    size_t n=strlen(v);assert(n<cap);memcpy(r,v,n);return (int)n;
}
static int reboot_exchange(void *ctx,const char *cmd,char *r,size_t cap){
    assert(!strcmp(cmd,"REBOOT\n"));
    const char *v=ctx;if(!v)return -1;
    size_t n=strlen(v);assert(n<cap);memcpy(r,v,n);return (int)n;
}
int main(void){
    pf_client reboot={reboot_exchange,"OK REBOOTING",1,0};
    assert(pf_provision_reboot(&reboot)==0&&!reboot.ready);
    reboot.ready=1;reboot.ctx="ERR BUSY";
    assert(pf_provision_reboot(&reboot)==-1&&reboot.ready);
    reboot.ctx="ERR REBOOT_NOT_REQUIRED";
    assert(pf_provision_reboot(&reboot)==-1&&reboot.ready);
    reboot.ctx=NULL;
    assert(pf_provision_reboot(&reboot)==-2&&!reboot.ready);
    pf_client protected_client={protected_exchange,NULL,1,0};
    assert(pf_provision_wifi(&protected_client,"Home","Example123")==-1);
    mock m={0};pf_client c={exchange,&m,1,0};
    assert(pf_provision_wifi(&c,"Home","short")==-1&&m.step==0);
    assert(!pf_provision_wifi(&c,"Home","Example123")&&m.step==4);
    m.step=0;m.fail=3;assert(pf_provision_wifi(&c,"Home","Example123")==-1&&m.step==4);
    return 0;
}
