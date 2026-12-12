#include "supervisor_fixture_wire.h"
#include <string.h>

static uint64_t get64(const unsigned char *p){
    uint64_t x=0;
    for(unsigned i=0;i<8;i++)x|=(uint64_t)p[i]<<(8u*i);
    return x;
}
static void put64(unsigned char *p,uint64_t x){
    for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(x>>(8u*i));
}
static void put32(unsigned char *p,uint32_t x){
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(x>>(8u*i));
}
bool pf_fixture_decode(const unsigned char *p,size_t n,pf_fixture_request *out){
    if(!out)return false;
    *out=(pf_fixture_request){0};
    if(!p||n!=PF_FIXTURE_REQUEST_SIZE||p[0]!=PF_FIXTURE_VERSION||
       p[1]<PF_FIX_ATTACH||p[1]>PF_FIX_STATE||p[3]||p[12]||p[13]||p[14]||p[15])return false;
    pf_fixture_request r={(pf_fixture_op)p[1],(pf_poll_view)p[2],get64(p+4)};
    if(r.op==PF_FIX_BEGIN){
        if(r.view<PF_POLL_WIFI||r.view>PF_POLL_DETAILS||r.ticket)return false;
    }else{
        if(r.view!=PF_POLL_NONE)return false;
        if((r.op==PF_FIX_CANCEL||r.op==PF_FIX_POLL)?!r.ticket:r.ticket!=0)return false;
    }
    *out=r;return true;
}
void pf_fixture_reply(unsigned char out[PF_FIXTURE_REPLY_SIZE],pf_fixture_op op,pf_fixture_code code,
                      pf_sup_phase phase,uint64_t epoch,uint64_t client,const pf_supervisor_reply *r){
    memset(out,0,PF_FIXTURE_REPLY_SIZE);
    out[0]=PF_FIXTURE_VERSION;out[1]=(unsigned char)op;out[2]=(unsigned char)code;out[3]=(unsigned char)phase;
    put64(out+4,epoch);put64(out+12,client);
    if(!r)return;
    put64(out+20,r->token.ticket);out[28]=(unsigned char)r->token.view;
    if(code!=PF_FIX_RESULT)return;
    out[29]=(unsigned char)r->outcome;
    if(r->outcome!=PF_STATUS_WORK_OK)return;
    const pf_status_sample *s=&r->sample;
    out[30]=(unsigned char)s->net.associated;out[31]=(unsigned char)s->net.ip;out[32]=(unsigned char)s->net.tailnet;
    out[33]=(unsigned char)s->wifi.rssi;out[34]=(unsigned char)s->wifi.auth;
    put32(out+36,s->wifi.ip);put32(out+40,s->wifi.gateway);put32(out+44,s->wifi.mask);put32(out+48,s->wifi.dns);
}
