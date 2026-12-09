#include "wifi_scan.h"
#include <stdio.h>
#include <string.h>
static int req(pf_client *c,const char *cmd,char *r,size_t cap){
    if(!c||!c->ready||c->opened)return -1;
    int n=c->exchange(c->ctx,cmd,r,cap);
    if(n<0||(size_t)n>=cap||memchr(r,0,(size_t)n)){c->ready=0;return -1;}
    r[n]=0;return 0;
}
int pf_wifi_scan_start(pf_client *c){
    char r[96];return req(c,"SCAN START\n",r,sizeof r)==0&&!strcmp(r,"OK SCAN")?0:-1;
}
int pf_wifi_scan_status(pf_client *c){
    char r[96];unsigned n;int end=0;
    if(req(c,"SCAN STATUS\n",r,sizeof r)<0)return -1;
    if(!strcmp(r,"SCAN BUSY"))return -2;
    if(strlen(r)>7||sscanf(r,"SCAN %2u%n",&n,&end)!=1||r[end]||n>12)return -1;
    return (int)n;
}
static int hex(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    return -1;
}
int pf_wifi_scan_get(pf_client *c,unsigned index,pf_wifi_ap *ap){
    char cmd[24],r[96];pf_wifi_ap tmp={0};int end=0;
    if(index>=12||!ap)return -1;
    snprintf(cmd,sizeof cmd,"SCAN GET %u\n",index);
    if(req(c,cmd,r,sizeof r)<0)return -1;
    if(sscanf(r,"AP %4d %3u %n",&tmp.rssi,&tmp.auth,&end)!=2||!end||
       tmp.rssi < -127||tmp.rssi>0||tmp.auth>255)return -1;
    size_t n=strlen(r+end);
    if(n>64||n%2)return -1;
    for(size_t i=0;i<n/2;i++){
        int a=hex(r[end+2*i]),b=hex(r[end+2*i+1]);
        if(a<0||b<0||!(a||b))return -1;
        tmp.ssid[i]=(unsigned char)((a<<4)|b);
    }
    tmp.length=(unsigned)n/2;*ap=tmp;return 0;
}
