#include "native_client.h"
#include <string.h>
static int fail(pf_client *c) { c->ready=0; c->opened=0; return -1; }
static int request(pf_client *c,const char *cmd,char *r,size_t cap) {
    int n=c->exchange(c->ctx,cmd,r,cap);
    if(n<0 || (size_t)n>=cap || memchr(r,0,(size_t)n)) return fail(c);
    r[n]=0; return n;
}
static int expect(pf_client *c,const char *cmd,const char *want) {
    char r[128];
    if(request(c,cmd,r,sizeof r)<0 || strcmp(r,want)) return fail(c);
    return 0;
}
int pf_client_hello(pf_client *c) {
    c->ready=0; c->opened=0;
    if(expect(c,"HELLO 1\n","OK 1")<0) return -1;
    c->ready=1; return 0;
}
int pf_client_status(pf_client *c) {
    char r[128];
    if(!c->ready || request(c,"STATUS\n",r,sizeof r)<0) return -1;
    if(!strcmp(r,"STATUS ONLINE")) return 1;
    if(!strcmp(r,"STATUS OFFLINE")) { c->opened=0; return 0; }
    return fail(c);
}
int pf_client_probe(pf_client *c) {
    char r[128];
    if(!c->ready || request(c,"PROBE\n",r,sizeof r)<0) return -1;
    if(!strcmp(r,"PROBE TCP_OK")) return 1;
    if(!strcmp(r,"ERR OFFLINE") || !strcmp(r,"ERR UNREACHABLE") ||
       !strcmp(r,"ERR PROBE_DISABLED")) return 0;
    return fail(c);
}
int pf_client_open(pf_client *c) {
    if(!c->ready || c->opened) return -1;
    if(expect(c,"OPEN\n","OK OPEN")<0) return -1;
    c->opened=1; return 0;
}
int pf_client_send(pf_client *c,const unsigned char *data,size_t n) {
    static const char h[]="0123456789abcdef";
    char cmd[127]="SEND ";
    if(!c->opened || !data || !n || n>60) return -1;
    for(size_t i=0;i<n;i++){cmd[5+2*i]=h[data[i]>>4];cmd[6+2*i]=h[data[i]&15];}
    cmd[5+2*n]='\n';cmd[6+2*n]=0;
    return expect(c,cmd,"OK SEND");
}
static int digit(char x) {
    if(x>='0'&&x<='9') return x-'0';
    if(x>='a'&&x<='f') return x-'a'+10;
    return -1;
}
int pf_client_recv(pf_client *c,unsigned char *data,size_t cap) {
    char r[128]; unsigned char tmp[60];
    if(!c->opened || !data || cap<60) return -1;
    int n=request(c,"RECV\n",r,sizeof r);
    if(n<0) return -1;
    if(!strcmp(r,"WAIT")) return 0;
    if(n<7 || n>125 || strncmp(r,"DATA ",5) || (n-5)%2) return fail(c);
    for(int i=0;i<(n-5)/2;i++){
        int a=digit(r[5+2*i]),b=digit(r[6+2*i]);
        if(a<0||b<0) return fail(c);
        tmp[i]=(unsigned char)((a<<4)|b);
    }
    memcpy(data,tmp,(size_t)(n-5)/2);return (n-5)/2;
}
int pf_client_close(pf_client *c) {
    if(!c->ready) return -1;
    if(expect(c,"CLOSE\n","OK CLOSE")<0) return -1;
    c->opened=0;return 0;
}
