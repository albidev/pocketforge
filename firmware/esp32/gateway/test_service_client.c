#include "service_client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {unsigned calls,fail_at;int malformed;} mock;
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    mock *m=ctx;m->calls++;
    if(m->fail_at==m->calls)return -1;
    if(!strcmp(cmd,"SERVICE LIST\n"))return snprintf(r,cap,"SERVICES 1");
    if(!strncmp(cmd,"SERVICE READ ",13)){
        unsigned index,off;char key[8];
        assert(sscanf(cmd+13,"%u %7s %u",&index,key,&off)==3&&index==0);
        const char *v=NULL;
        if(!strcmp(key,"ID"))v="hermes";
        else if(!strcmp(key,"NAME"))v="Hermes";
        else if(!strcmp(key,"HOST"))v="long-hostname-for-segmented-read.example.ts.net";
        else if(!strcmp(key,"IP"))v="100.64.1.2";
        else if(!strcmp(key,"PATH"))v="/health";
        else if(!strcmp(key,"REF"))v="";
        else if(!strcmp(key,"PORT"))v="443";
        assert(v&&off<=strlen(v));
        if(m->malformed)return snprintf(r,cap,"FIELD 2 zz");
        int n=snprintf(r,cap,"FIELD %u ",(unsigned)strlen(v));
        for(unsigned j=off;v[j]&&j-off<32;j++)n+=snprintf(r+n,cap-(size_t)n,"%02x",(unsigned char)v[j]);
        return n;
    }
    if(!strcmp(cmd,"SERVICE HEALTH hermes\n"))return snprintf(r,cap,m->malformed?"HEALTH TLS_VERIFIED extra":"HEALTH TLS_VERIFIED");
    assert(!strncmp(cmd,"SERVICE ",8));
    return snprintf(r,cap,"OK SERVICE");
}
int main(void){
    mock m={0};pf_client c={exchange,&m,1,0};unsigned count=0;pf_service_profile p={0};
    assert(!pf_service_client_list(&c,&count)&&count==1);
    assert(!pf_service_client_get(&c,0,&p)&&p.port==443&&!strcmp(p.host,"long-hostname-for-segmented-read.example.ts.net"));
    m.malformed=1;assert(pf_service_client_get(&c,0,&p)<0);m.malformed=0;
    assert(!pf_service_client_save(&c,&p));
    assert(!pf_service_client_delete(&c,p.id));
    pf_health_result health=PF_HEALTH_UNKNOWN;
    assert(!pf_service_client_health(&c,"hermes",&health)&&health==PF_HEALTH_TLS_VERIFIED);
    m.malformed=1;assert(pf_service_client_health(&c,"hermes",&health)<0&&health==PF_HEALTH_UNKNOWN);m.malformed=0;
    unsigned before=m.calls;
    assert(pf_service_client_health(&c,"bad id",&health)<0&&m.calls==before);
    m.fail_at=m.calls+3;assert(pf_service_client_save(&c,&p)==-2&&!c.ready&&m.calls==m.fail_at);
    return 0;
}
