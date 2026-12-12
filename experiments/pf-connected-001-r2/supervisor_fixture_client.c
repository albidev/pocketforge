#define _POSIX_C_SOURCE 200809L
#include "supervisor_fixture_client.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define POLL_MS UINT64_C(50)
static uint64_t u64(const unsigned char *p){
    uint64_t v=0;
    for(unsigned i=0;i<8;i++)v|=(uint64_t)p[i]<<(8u*i);
    return v;
}
static uint32_t u32(const unsigned char *p){
    uint32_t v=0;
    for(unsigned i=0;i<4;i++)v|=(uint32_t)p[i]<<(8u*i);
    return v;
}
static void request_bytes(unsigned char *p,pf_fixture_op op,pf_poll_view view,uint64_t ticket){
    memset(p,0,PF_FIXTURE_REQUEST_SIZE);
    p[0]=PF_FIXTURE_VERSION;p[1]=(unsigned char)op;p[2]=(unsigned char)view;
    for(unsigned i=0;i<8;i++)p[4+i]=(unsigned char)(ticket>>(8u*i));
}
static bool private_peer(int fd){
    int type=0;socklen_t n=sizeof type;
    struct sockaddr_storage a;socklen_t len=sizeof a;
    return !getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&n)&&type==SOCK_SEQPACKET&&
           !getpeername(fd,(struct sockaddr *)&a,&len)&&a.ss_family==AF_UNIX;
}
bool pf_fixture_client_open(pf_fixture_client *c,int fd,uint64_t epoch,uint64_t now){
    if(!c||c->phase!=PF_FC_CLOSED||fd<0||!epoch||
       now>UINT64_MAX-PF_SUPERVISOR_CLIENT_BUDGET_MS||!private_peer(fd))return false;
#ifndef MSG_NOSIGNAL
#ifdef SO_NOSIGPIPE
    int one=1;
    if(setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one))return false;
#else
    return false;
#endif
#endif
    int flags=fcntl(fd,F_GETFD);
    if(flags<0||fcntl(fd,F_SETFD,flags|FD_CLOEXEC))return false;
    *c=(pf_fixture_client){.phase=PF_FC_ATTACH_SEND,.fd=fd,.epoch=epoch,
        .last_ms=now,.deadline_ms=now+PF_SUPERVISOR_CLIENT_BUDGET_MS};
    return true;
}
void pf_fixture_client_close(pf_fixture_client *c){
    if(!c)return;
    if(c->phase!=PF_FC_CLOSED)close(c->fd);
    *c=(pf_fixture_client){.fd=-1};
}
static pf_fixture_client_event fail(pf_fixture_client *c){
    pf_fixture_client_close(c);return PF_FC_DISCONNECTED;
}
bool pf_fixture_client_begin(pf_fixture_client *c,pf_poll_view view,uint64_t now){
    if(!c||c->phase!=PF_FC_READY||view<PF_POLL_WIFI||view>PF_POLL_DETAILS||
       now<c->last_ms||now>UINT64_MAX-PF_SUPERVISOR_CLIENT_BUDGET_MS)return false;
    c->view=view;c->last_ms=now;c->deadline_ms=now+PF_SUPERVISOR_CLIENT_BUDGET_MS;
    c->phase=PF_FC_BEGIN_SEND;return true;
}
static bool retry(void){return errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK;}
static pf_fixture_client_event send_one(pf_fixture_client *c,pf_fixture_op op,pf_fixture_client_phase next){
    unsigned char p[PF_FIXTURE_REQUEST_SIZE];
    request_bytes(p,op,op==PF_FIX_BEGIN?c->view:PF_POLL_NONE,
                  op==PF_FIX_POLL?c->request.token.ticket:0);
    int flags=MSG_DONTWAIT;
#ifdef MSG_NOSIGNAL
    flags|=MSG_NOSIGNAL;
#endif
    ssize_t n=send(c->fd,p,sizeof p,flags);
    if(n<0&&retry())return PF_FC_WAIT;
    if(n!=(ssize_t)sizeof p)return fail(c);
    c->phase=next;return PF_FC_WAIT;
}
static bool decode_reply(const unsigned char *p,pf_fixture_op op,pf_supervisor_reply *r,
                         pf_fixture_code *code,pf_sup_phase *phase){
    if(p[0]!=PF_FIXTURE_VERSION||p[1]!=(unsigned char)op||p[2]<PF_FIX_OK||
       p[2]>PF_FIX_RESULT||p[3]>PF_SUP_QUARANTINED)return false;
    *code=(pf_fixture_code)p[2];*phase=(pf_sup_phase)p[3];
    *r=(pf_supervisor_reply){.token={u64(p+4),u64(p+12),u64(p+20),(pf_poll_view)p[28]}};
    if(*code==PF_FIX_RESULT){
        if(op!=PF_FIX_POLL||p[29]>PF_STATUS_WORK_OK)return false;
        r->outcome=(pf_status_work_outcome)p[29];
        if(r->outcome==PF_STATUS_WORK_OK){
            r->sample.net=(pf_net_report){(pf_conn_state)p[30],(pf_conn_state)p[31],(pf_conn_state)p[32]};
            r->sample.wifi=(pf_wifi_detail){u32(p+36),u32(p+40),u32(p+44),u32(p+48),p[33],p[34]};
        }
    }
    const pf_supervisor_reply *payload=NULL;
    if((op==PF_FIX_BEGIN&&*code==PF_FIX_OK)||*code==PF_FIX_RESULT)payload=r;
    unsigned char canonical[PF_FIXTURE_REPLY_SIZE];
    pf_fixture_reply(canonical,op,*code,*phase,r->token.epoch,r->token.client,payload);
    return !memcmp(canonical,p,sizeof canonical);
}
pf_fixture_client_event pf_fixture_client_step(pf_fixture_client *c,bool eligible,bool clock_ok,
                                               uint64_t now,pf_supervisor_reply *out){
    if(out)*out=(pf_supervisor_reply){0};
    if(!c||c->phase==PF_FC_CLOSED)return PF_FC_DISCONNECTED;
    if(!out||!eligible||!clock_ok||now<c->last_ms||
       (c->phase!=PF_FC_READY&&now>=c->deadline_ms))return fail(c);
    c->last_ms=now;
    switch(c->phase){
    case PF_FC_READY:return PF_FC_IDLE;
    case PF_FC_ATTACH_SEND:return send_one(c,PF_FIX_ATTACH,PF_FC_ATTACH_WAIT);
    case PF_FC_BEGIN_SEND:return send_one(c,PF_FIX_BEGIN,PF_FC_BEGIN_WAIT);
    case PF_FC_POLL_SEND:
        if(now<c->next_poll_ms)return PF_FC_WAIT;
        return send_one(c,PF_FIX_POLL,PF_FC_POLL_WAIT);
    default:break;
    }
    pf_fixture_op op=c->phase==PF_FC_ATTACH_WAIT?PF_FIX_ATTACH:
                     c->phase==PF_FC_BEGIN_WAIT?PF_FIX_BEGIN:PF_FIX_POLL;
    unsigned char p[PF_FIXTURE_REPLY_SIZE+1];
    ssize_t n=recv(c->fd,p,sizeof p,MSG_DONTWAIT);
    if(n<0&&retry())return PF_FC_WAIT;
    pf_supervisor_reply r;
    pf_fixture_code code;
    pf_sup_phase phase;
    if(n!=PF_FIXTURE_REPLY_SIZE||!decode_reply(p,op,&r,&code,&phase)||
       r.token.epoch!=c->epoch)return fail(c);
    if(op==PF_FIX_ATTACH){
        if(code!=PF_FIX_OK||(phase!=PF_SUP_IDLE&&phase!=PF_SUP_DRAINING)||
           !pf_status_client_bind(&c->request,c->epoch,r.token.client))return fail(c);
        c->phase=PF_FC_READY;return PF_FC_IDLE;
    }
    if(r.token.client!=c->request.client)return fail(c);
    if(op==PF_FIX_BEGIN){
        if(code==PF_FIX_DENIED&&(phase==PF_SUP_IDLE||phase==PF_SUP_BUSY||phase==PF_SUP_DRAINING)){
            c->phase=PF_FC_READY;return PF_FC_DENIED;
        }
        if(code!=PF_FIX_OK||phase!=PF_SUP_BUSY||r.token.view!=c->view||
           !pf_status_client_arm(&c->request,r.token,true,now))return fail(c);
        c->request.deadline_ms=c->deadline_ms;
        c->next_poll_ms=now;c->phase=PF_FC_POLL_SEND;return PF_FC_WAIT;
    }
    if(code==PF_FIX_PENDING&&phase==PF_SUP_BUSY){
        c->next_poll_ms=now>UINT64_MAX-POLL_MS?UINT64_MAX:now+POLL_MS;
        c->phase=PF_FC_POLL_SEND;return PF_FC_WAIT;
    }
    if(code!=PF_FIX_RESULT||phase!=PF_SUP_IDLE||
       !pf_status_client_take(&c->request,&r,true,true,now,out)||
       (r.outcome==PF_STATUS_WORK_OK&&out->outcome!=PF_STATUS_WORK_OK)){
        *out=(pf_supervisor_reply){0};return fail(c);
    }
    c->phase=PF_FC_READY;return PF_FC_RESULT;
}
