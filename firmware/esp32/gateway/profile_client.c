#include "profile_client.h"
#include <string.h>
#include <stdio.h>
static int request(pf_client *c,const char *cmd,char *r,size_t cap){
    if(!c||!c->ready||c->opened||!c->exchange)return -1;
    int n=c->exchange(c->ctx,cmd,r,cap);
    if(n<0||(size_t)n>=cap||memchr(r,0,(size_t)n)){c->ready=0;return -2;}
    r[n]=0;return n;
}
int pf_profile_list(pf_client *c,unsigned *count,int *active){
    if(!count||!active)return -1;
    char r[96];int n=request(c,"PROFILE LIST\n",r,sizeof r);
    if(n<12||memcmp(r,"PROFILES ",9)||r[9]<'0'||r[9]>'8'||r[10]!=' ')return -1;
    unsigned k=(unsigned)(r[9]-'0');int a;
    if(n==13&&!strcmp(r+11,"-1"))a=-1;
    else if(n==12&&r[11]>='0'&&r[11]<='7')a=r[11]-'0';
    else return -1;
    if((k==0&&a!=-1)||(k>0&&(a<0||(unsigned)a>=k)))return -1;
    *count=k;*active=a;return 0;
}
static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
int pf_profile_get(pf_client *c,unsigned index,char ssid[33]){
    if(!ssid||index>=8)return -1;
    ssid[0]=0;
    char cmd[32],r[96],tmp[33]={0};
    snprintf(cmd,sizeof cmd,"PROFILE GET %u\n",index);
    int n=request(c,cmd,r,sizeof r);
    if(n<12||n>74||memcmp(r,"PROFILE ",8)||r[8]!=(char)('0'+index)||r[9]!=' '||(n-10)%2)return -1;
    for(int i=10;i<n;i+=2){int a=hex(r[i]),b=hex(r[i+1]);if(a<0||b<0)return -1;int v=a*16+b;if(v<32||v>126)return -1;tmp[(i-10)/2]=(char)v;}
    memcpy(ssid,tmp,sizeof tmp);return 0;
}
static int mutate(pf_client *c,unsigned index,const char *op,const char *ack){
    if(index>=8||!c||!c->ready||c->opened||!c->exchange)return -1;
    char cmd[32],r[96];snprintf(cmd,sizeof cmd,"PROFILE %s %u\n",op,index);
    int n=request(c,cmd,r,sizeof r);
    if(n>=0&&!strcmp(r,ack))return 0;
    if(n>=0&&(!strcmp(r,"ERR PROFILE")||!strcmp(r,"ERR BUSY")))return -1;
    c->ready=0;return -2;
}
int pf_profile_select(pf_client *c,unsigned i){return mutate(c,i,"SELECT","OK REBOOT_REQUIRED");}
int pf_profile_delete(pf_client *c,unsigned i){return mutate(c,i,"DELETE","OK PROFILE");}
