#include "native_client.h"
#include <assert.h>
#include <string.h>
typedef struct { const char *cmd,*reply; } step;
typedef struct { const step *steps; size_t i,n; } mock;
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    mock *m=ctx; assert(m->i<m->n);
    const step *s=&m->steps[m->i++];assert(!strcmp(cmd,s->cmd));
    size_t n=strlen(s->reply);assert(n<cap);memcpy(r,s->reply,n);return (int)n;
}
int main(void){
    const step steps[]={{"HELLO 1\n","OK 1"},{"STATUS\n","STATUS ONLINE"},{"PROBE\n","PROBE TCP_OK"},{"OPEN\n","OK OPEN"},{"SEND 00ff\n","OK SEND"},{"RECV\n","WAIT"},{"RECV\n","DATA 00ff"},{"RECV\n","DATA zz"}};
    mock m={steps,0,sizeof steps/sizeof *steps};pf_client c={exchange,&m,0,0};
    unsigned char data[60]={0,255};
    assert(!pf_client_hello(&c));assert(pf_client_status(&c)==1);assert(pf_client_probe(&c)==1);assert(!pf_client_open(&c));
    assert(!pf_client_send(&c,data,2));assert(!pf_client_recv(&c,data,sizeof data));
    assert(pf_client_recv(&c,data,sizeof data)==2 && data[0]==0 && data[1]==255);
    assert(pf_client_recv(&c,data,sizeof data)==-1 && !c.ready && !c.opened);
    assert(m.i==m.n);return 0;
}
