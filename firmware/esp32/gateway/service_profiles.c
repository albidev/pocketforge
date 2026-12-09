#include "service_profiles.h"
#include <string.h>
static int token(const char *s,size_t cap,int host){
    size_t n=0;
    for(;n<cap&&s[n];n++){
        char c=s[n];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||(host?c=='.':c=='_')))return 0;
    }
    return n>0&&n<cap;
}
static int dns_host(const char *s){
    unsigned label=0;
    for(;*s;s++){
        if(*s=='.'){if(!label||s[-1]=='-')return 0;label=0;continue;}
        if(!label&&*s=='-')return 0;
        if(++label>63)return 0;
    }
    return label&&s[-1]!='-';
}
static int tailnet(const char *s){
    unsigned v[4]={0};
    for(unsigned i=0;i<4;i++){
        unsigned n=0;
        while(*s>='0'&&*s<='9'){if(++n>3)return 0;v[i]=v[i]*10+(unsigned)(*s++-'0');}
        if(!n||v[i]>255)return 0;
        if(i<3){if(*s++!='.')return 0;}else if(*s)return 0;
    }
    return v[0]==100&&v[1]>=64&&v[1]<=127;
}
int pf_service_validate(const pf_service_profile *p){
    if(!p||!p->port||!token(p->id,sizeof p->id,0)||!token(p->host,sizeof p->host,1)||!dns_host(p->host)||
       !memchr(p->ip,0,sizeof p->ip)||!tailnet(p->ip)||
       !memchr(p->name,0,sizeof p->name)||!p->name[0]||
       !memchr(p->path,0,sizeof p->path)||p->path[0]!='/'||p->path[1]=='/'||
       !memchr(p->credential_ref,0,sizeof p->credential_ref))return -1;
    if(p->credential_ref[0]&&!token(p->credential_ref,16,0))return -1;
    for(const char *s=p->name;*s;s++)if((unsigned char)*s<32||(unsigned char)*s>126)return -1;
    for(const char *s=p->path;*s;s++)if((unsigned char)*s<=32||(unsigned char)*s>=127||*s=='?'||*s=='#'||*s=='\\')return -1;
    return 0;
}
int pf_service_put(pf_service_profiles *p,const pf_service_profile *entry){
    if(!p||p->count>PF_SERVICE_MAX||pf_service_validate(entry)<0)return -1;
    unsigned i=0;while(i<p->count&&strcmp(p->entries[i].id,entry->id))i++;
    if(i==PF_SERVICE_MAX)return -1;
    p->entries[i]=*entry;if(i==p->count)p->count++;return (int)i;
}
int pf_service_remove(pf_service_profiles *p,const char *id){
    if(!p||!id||p->count>PF_SERVICE_MAX)return -1;
    unsigned i=0;while(i<p->count&&strcmp(p->entries[i].id,id))i++;
    if(i==p->count)return -1;
    memmove(&p->entries[i],&p->entries[i+1],(p->count-i-1)*sizeof p->entries[0]);
    memset(&p->entries[--p->count],0,sizeof p->entries[0]);return 0;
}
