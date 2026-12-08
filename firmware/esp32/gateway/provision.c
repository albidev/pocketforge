#include "provision.h"
#include <string.h>
static void wipe(char *p,size_t n){volatile char *v=p;while(n--)*v++=0;}
static int valid(const char *p,size_t min,size_t max){
    if(!p)return 0;
    size_t n=0;
    while(n<=max&&p[n]){if((unsigned char)p[n]<32||(unsigned char)p[n]>126)return 0;n++;}
    return n>=min&&n<=max;
}
static int send(pf_client *c,const char *prefix,const char *value,const char *want){
    char cmd[129]={0},r[128]={0};
    size_t n=strlen(prefix),v=strlen(value);
    memcpy(cmd,prefix,n);memcpy(cmd+n,value,v);cmd[n+v]='\n';
    int len=c->exchange(c->ctx,cmd,r,sizeof r);
    wipe(cmd,sizeof cmd);
    int rc=-2;
    if(len>=0&&(size_t)len<sizeof r&&!memchr(r,0,(size_t)len)){
        r[len]=0;
        if(!strcmp(r,want))rc=0;
        else if(!strcmp(r,"ERR CONFIG"))rc=-1;
    }
    wipe(r,sizeof r);
    if(rc==-2)c->ready=0;
    return rc;
}
int pf_provision_wifi(pf_client *c,const char *ssid,const char *password){
    if(!c||!c->ready||c->opened||!c->exchange||!valid(ssid,1,32)||!valid(password,8,63))return -1;
    char mode[32]={0};
    int n=c->exchange(c->ctx,"CFG MODE\n",mode,sizeof mode);
    if(n==13&&!memcmp(mode,"CFG PROTECTED",13))return -1;
    if(n!=15||memcmp(mode,"CFG DEVELOPMENT",15)){c->ready=0;return -2;}
    int rc=send(c,"CFG CANCEL","","OK CONFIG");
    if(!rc)rc=send(c,"CFG SSID ",ssid,"OK CONFIG");
    if(!rc)rc=send(c,"CFG PASS ",password,"OK CONFIG");
    if(!rc)rc=send(c,"CFG SAVE","","OK REBOOT_REQUIRED");
    if(rc==-1&&send(c,"CFG CANCEL","","OK CONFIG")!=0)return -2;
    return rc;
}

int pf_provision_reboot(pf_client *c){
    if(!c||!c->ready||c->opened||!c->exchange)return -1;
    char r[128]={0};
    int n=c->exchange(c->ctx,"REBOOT\n",r,sizeof r);
    if(n==8&&!memcmp(r,"ERR BUSY",8))return -1;
    if(n==23&&!memcmp(r,"ERR REBOOT_NOT_REQUIRED",23))return -1;
    c->ready=0;
    return n==12&&!memcmp(r,"OK REBOOTING",12)?0:-2;
}
