#define _POSIX_C_SOURCE 200809L
#include "supervisor_fixture_client.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static void pair(int fd[2]){assert(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,fd));}
static void received(int fd,pf_fixture_op op,pf_poll_view view,uint64_t ticket){
    unsigned char p[17];pf_fixture_request r;
    ssize_t n=recv(fd,p,sizeof p,MSG_DONTWAIT);
    assert(n==16&&pf_fixture_decode(p,(size_t)n,&r));
    assert(r.op==op&&r.view==view&&r.ticket==ticket);
}
static void reply(int fd,pf_fixture_op op,pf_fixture_code code,pf_sup_phase phase,
                  uint64_t epoch,uint64_t client,const pf_supervisor_reply *r){
    unsigned char p[64];pf_fixture_reply(p,op,code,phase,epoch,client,r);
    assert(send(fd,p,sizeof p,0)==sizeof p);
}
static void setup(pf_fixture_client *c,int fd[2],pf_supervisor_reply *out){
    pair(fd);assert(pf_fixture_client_open(c,fd[0],1,100));
    assert(fcntl(fd[0],F_GETFD)&FD_CLOEXEC);
    assert(pf_fixture_client_step(c,true,true,100,out)==PF_FC_WAIT);
    received(fd[1],PF_FIX_ATTACH,PF_POLL_NONE,0);
    assert(pf_fixture_client_step(c,true,true,101,out)==PF_FC_WAIT);
    reply(fd[1],PF_FIX_ATTACH,PF_FIX_OK,PF_SUP_IDLE,1,1,0);
    assert(pf_fixture_client_step(c,true,true,102,out)==PF_FC_IDLE);
}
static pf_supervisor_reply begin(pf_fixture_client *c,int fd,pf_supervisor_reply *out,uint64_t ticket,uint64_t now){
    assert(pf_fixture_client_begin(c,PF_POLL_WIFI,now));
    assert(!pf_fixture_client_begin(c,PF_POLL_WIFI,now));
    assert(pf_fixture_client_step(c,true,true,now,out)==PF_FC_WAIT);
    received(fd,PF_FIX_BEGIN,PF_POLL_WIFI,0);
    pf_supervisor_reply r={.token={1,1,ticket,PF_POLL_WIFI},
        .outcome=PF_STATUS_WORK_OK,.sample={.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP}}};
    reply(fd,PF_FIX_BEGIN,PF_FIX_OK,PF_SUP_BUSY,1,1,&r);
    assert(pf_fixture_client_step(c,true,true,now+1,out)==PF_FC_WAIT);
    assert(pf_fixture_client_step(c,true,true,now+1,out)==PF_FC_WAIT);
    received(fd,PF_FIX_POLL,PF_POLL_NONE,ticket);
    return r;
}
int main(void){
    pf_fixture_client c={0};pf_supervisor_reply out;
    int fd[2];setup(&c,fd,&out);
    pf_supervisor_reply r=begin(&c,fd[1],&out,1,200);
    reply(fd[1],PF_FIX_POLL,PF_FIX_PENDING,PF_SUP_BUSY,1,1,0);
    assert(pf_fixture_client_step(&c,true,true,202,&out)==PF_FC_WAIT);
    assert(pf_fixture_client_step(&c,true,true,251,&out)==PF_FC_WAIT);
    unsigned char p[64];assert(recv(fd[1],p,sizeof p,MSG_DONTWAIT)<0&&(errno==EAGAIN||errno==EWOULDBLOCK));
    assert(pf_fixture_client_step(&c,true,true,252,&out)==PF_FC_WAIT);
    received(fd[1],PF_FIX_POLL,PF_POLL_NONE,1);
    reply(fd[1],PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,1,&r);
    assert(pf_fixture_client_step(&c,true,true,253,&out)==PF_FC_RESULT&&out.sample.net.tailnet==PF_CONN_UP);
    assert(pf_fixture_client_step(&c,true,true,254,&out)==PF_FC_IDLE&&!out.token.ticket);
    r=begin(&c,fd[1],&out,2,300);r.sample.net.ip=PF_CONN_DOWN;
    reply(fd[1],PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,1,&r);
    assert(pf_fixture_client_step(&c,true,true,302,&out)==PF_FC_DISCONNECTED&&!out.token.ticket);
    assert(!close(fd[1]));

    setup(&c,fd,&out);
    assert(pf_fixture_client_begin(&c,PF_POLL_WIFI,200));
    assert(pf_fixture_client_step(&c,true,true,200,&out)==PF_FC_WAIT);
    received(fd[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    assert(pf_fixture_client_step(&c,true,true,2199,&out)==PF_FC_WAIT);
    assert(pf_fixture_client_step(&c,true,true,2200,&out)==PF_FC_DISCONNECTED);
    assert(recv(fd[1],p,sizeof p,MSG_DONTWAIT)==0);assert(!close(fd[1]));

    setup(&c,fd,&out);
    r=begin(&c,fd[1],&out,1,200);
    reply(fd[1],PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,1,&r);
    assert(pf_fixture_client_step(&c,false,true,202,&out)==PF_FC_DISCONNECTED&&!out.token.ticket);
    assert(!close(fd[1]));

    setup(&c,fd,&out);assert(!close(fd[1]));
    assert(pf_fixture_client_begin(&c,PF_POLL_WIFI,200));
    assert(pf_fixture_client_step(&c,true,true,200,&out)==PF_FC_DISCONNECTED);

    setup(&c,fd,&out);
    r=begin(&c,fd[1],&out,1,200);r.token.ticket=2;
    reply(fd[1],PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,1,&r);
    assert(pf_fixture_client_step(&c,true,true,202,&out)==PF_FC_DISCONNECTED&&!out.token.ticket);
    assert(!close(fd[1]));

    setup(&c,fd,&out);
    assert(pf_fixture_client_begin(&c,PF_POLL_WIFI,200));
    assert(pf_fixture_client_step(&c,true,true,200,&out)==PF_FC_WAIT);
    received(fd[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    reply(fd[1],PF_FIX_BEGIN,PF_FIX_DENIED,PF_SUP_DRAINING,1,1,0);
    assert(pf_fixture_client_step(&c,true,true,201,&out)==PF_FC_DENIED);
    assert(pf_fixture_client_step(&c,true,true,202,&out)==PF_FC_IDLE);
    assert(pf_fixture_client_step(&c,true,false,203,&out)==PF_FC_DISCONNECTED);
    assert(!close(fd[1]));
    pf_fixture_client_close(&c);
    puts("PASS private client: nonblocking steps, cadence, deadline before ack, malformed/late result, eligibility, disconnect and explicit retry");
    return 0;
}
