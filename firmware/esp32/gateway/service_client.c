#include "service_client.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int request(pf_client *c,const char *cmd,char r[128]){
    if(!c||!c->ready||c->opened||!c->exchange)return -1;
    int n=c->exchange(c->ctx,cmd,r,128);
    if(n<0||n>=128||memchr(r,0,(size_t)n)){c->ready=0;return -2;}
    r[n]=0;return n;
}
int pf_service_client_list(pf_client *c,unsigned *count){
    char r[128];if(!count)return -1;
    int n=request(c,"SERVICE LIST\n",r);
    if(n!=10||memcmp(r,"SERVICES ",9)||r[9]<'0'||r[9]>'8')return -1;
    *count=(unsigned)(r[9]-'0');return 0;
}
static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static int field(pf_client *c,unsigned i,const char *key,char *dst,size_t cap){
    size_t off=0,total=0;
    do{
        char cmd[64],r[128];snprintf(cmd,sizeof cmd,"SERVICE READ %u %s %u\n",i,key,(unsigned)off);
        int n=request(c,cmd,r);if(n<8||memcmp(r,"FIELD ",6))return -1;
        char *end; if(r[6]<'0'||r[6]>'9')return -1;
        unsigned long len=strtoul(r+6,&end,10);
        if(*end!=' '||len>=cap||len<off||(off&&len!=total))return -1;
        total=(size_t)len;end++;
        size_t chunk=total-off;if(chunk>32)chunk=32;
        if(strlen(end)!=chunk*2)return -1;
        for(size_t j=0;j<chunk;j++){int a=hex(end[2*j]),b=hex(end[2*j+1]);if(a<0||b<0||a*16+b<32||a*16+b>126)return -1;dst[off+j]=(char)(a*16+b);}
        off+=chunk;
    }while(off<total);
    dst[off]=0;return 0;
}
int pf_service_client_get(pf_client *c,unsigned i,pf_service_profile *out){
    if(!out||i>=PF_SERVICE_MAX)return -1;
    pf_service_profile p={0};char port[6];
    if(field(c,i,"ID",p.id,sizeof p.id)||field(c,i,"NAME",p.name,sizeof p.name)||field(c,i,"HOST",p.host,sizeof p.host)||field(c,i,"IP",p.ip,sizeof p.ip)||field(c,i,"PATH",p.path,sizeof p.path)||field(c,i,"REF",p.credential_ref,sizeof p.credential_ref)||field(c,i,"PORT",port,sizeof port))return -1;
    if(!port[0]||strspn(port,"0123456789")!=strlen(port))return -1;
    unsigned long v=strtoul(port,NULL,10);if(!v||v>65535)return -1;p.port=(uint16_t)v;
    if(pf_service_validate(&p))return -1;
    *out=p;return 0;
}
static int ack(pf_client *c,const char *cmd){
    char r[128];int n=request(c,cmd,r);
    if(n>=0&&!strcmp(r,"OK SERVICE"))return 0;
    if(n>=0&&(!strcmp(r,"ERR SERVICE")||!strcmp(r,"ERR BUSY")))return -1;
    if(c)c->ready=0;
    return -2;
}
static int set(pf_client *c,const char *key,const char *value){
    char cmd[96];size_t n=strlen(value),off=0;
    do{size_t k=n-off;if(k>32)k=32;
        snprintf(cmd,sizeof cmd,"SERVICE %s %s %.*s\n",off?"APPEND":"SET",key,(int)k,value+off);
        int rc=ack(c,cmd);if(rc)return rc;off+=k;
    }while(off<n);return 0;
}
int pf_service_client_save(pf_client *c,const pf_service_profile *p){
    if(!c||!c->ready||c->opened||pf_service_validate(p))return -1;
    char cmd[64],port[6];snprintf(cmd,sizeof cmd,"SERVICE BEGIN %s\n",p->id);
    int rc=ack(c,cmd);if(rc)return rc;
    snprintf(port,sizeof port,"%u",(unsigned)p->port);
    const char *keys[]={"NAME","HOST","IP","PATH","REF","PORT"};
    const char *values[]={p->name,p->host,p->ip,p->path,p->credential_ref,port};
    for(unsigned i=0;i<6;i++){
        if(i==0||i==4){char line[96];snprintf(line,sizeof line,"SERVICE SET %s %s\n",keys[i],values[i]);rc=ack(c,line);}
        else rc=set(c,keys[i],values[i]);
        if(rc){if(rc==-1)(void)ack(c,"SERVICE CANCEL\n");return rc;}
    }
    rc=ack(c,"SERVICE SAVE\n");if(rc==-1)(void)ack(c,"SERVICE CANCEL\n");return rc;
}
int pf_service_client_delete(pf_client *c,const char *id){
    if(!c||!c->ready||c->opened||!id||!id[0]||strlen(id)>=24||strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(id))return -1;
    char cmd[64];snprintf(cmd,sizeof cmd,"SERVICE DELETE %s\n",id);return ack(c,cmd);
}

int pf_service_client_health(pf_client *c,const char *id,pf_health_result *out){
    if(!out)return -1;
    *out=PF_HEALTH_UNKNOWN;
    if(!id||!id[0]||strlen(id)>=24||strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(id))return -1;
    char cmd[64],r[128];
    snprintf(cmd,sizeof cmd,"SERVICE HEALTH %s\n",id);
    int n=request(c,cmd,r);
    if(n<0)return n;
    static const char *const replies[]={"HEALTH OFFLINE","HEALTH CLOCK_REQUIRED","HEALTH TRUST_REQUIRED","HEALTH TCP_FAILED","HEALTH TLS_FAILED","HEALTH RESOURCE_ERROR","HEALTH TLS_VERIFIED"};
    for(unsigned i=0;i<sizeof replies/sizeof replies[0];i++)
        if(!strcmp(r,replies[i])){*out=(pf_health_result)(i+1);return 0;}
    return -1;
}
