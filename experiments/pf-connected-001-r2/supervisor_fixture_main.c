#define _POSIX_C_SOURCE 200809L
#define _LARGEFILE64_SOURCE 1
/* Standalone host fixture, NEVER a stock service or live USB backend.
 * Only pre-opened private descriptors from the trusted test harness. */
#include "supervisor_fixture_wire.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include "stock_stat.h"
#include <sys/wait.h>
#include <unistd.h>

typedef struct {int fd;uint64_t client;} channel;
typedef struct {
    pf_status_supervisor owner;
    channel channels[2];
    int gate,lease;
    pid_t child;
    pf_status_token token;
    bool cached;
    pf_supervisor_reply reply;
} fixture;

static int descriptor(const char *arg){
    if(!arg||!*arg)return -1;
    for(const char *p=arg;*p;p++)if(*p<'0'||*p>'9')return -1;
    char *end;
    errno=0;long n=strtol(arg,&end,10);
    return errno||*end||n<3||n>INT_MAX?-1:(int)n;
}
static bool private_channel(int fd){
    int type=0;socklen_t len=sizeof type;
    struct sockaddr_storage address;socklen_t alen=sizeof address;
    if(getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&len)||type!=SOCK_SEQPACKET||
       getsockname(fd,(struct sockaddr *)&address,&alen)||address.ss_family!=AF_UNIX)return false;
    int flags=fcntl(fd,F_GETFL);
    return flags>=0&&fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
}
static void drop(fixture *f,channel *c){
    if(c->client){
        pf_supervisor_disconnect(&f->owner,c->client);
        if(f->cached&&f->reply.token.client==c->client)f->cached=false;
    }
    if(c->fd>=0)close(c->fd);
    *c=(channel){.fd=-1};
}
static void worker(fixture *f){
    /* No exec, device access, inherited client channels, or arbitrary work. */
    for(unsigned i=0;i<2;i++)if(f->channels[i].fd>=0)close(f->channels[i].fd);
    unsigned char byte=0;ssize_t n;
    do n=read(f->gate,&byte,1);while(n<0&&errno==EINTR);
    if(n==1&&byte=='X'){raise(SIGKILL);_exit(3);}
    _exit(n==1&&byte=='S'?0:1);
}
static void reap(fixture *f){
    if(f->child<=0)return;
    int status;
    pid_t done=waitpid(f->child,&status,WNOHANG);
    if(done==0||(done<0&&errno==EINTR))return;
    if(done!=f->child){
        /* Never release the logical slot on uncertain wait ownership. */
        pf_supervisor_lease_lost(&f->owner);
        f->cached=false;f->child=0;return;
    }
    f->child=0;
    pf_status_sample sample={.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP}};
    if(f->token.view==PF_POLL_DETAILS){
        sample.wifi=(pf_wifi_detail){.ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,.dns=0xc0000201u,.rssi=60,.auth=1};
    }
    /* This child only reads a synthetic pipe, so reaping is cleanup evidence
     * for the fixture. Never infer actual USB cleanup from waitpid alone. */
    pf_status_work_outcome outcome=WIFEXITED(status)&&WEXITSTATUS(status)==0?PF_STATUS_WORK_OK:PF_STATUS_WORK_FAILED;
    f->cached=pf_supervisor_finish(&f->owner,f->token,PF_CLEANUP_CONFIRMED,outcome,&sample,&f->reply);
    f->token=(pf_status_token){0};
}
static void handle(fixture *f,channel *c){
    unsigned char in[PF_FIXTURE_REQUEST_SIZE+1],out[PF_FIXTURE_REPLY_SIZE];
    ssize_t n=recv(c->fd,in,sizeof in,0);
    if(n<0&&(errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK))return;
    if(n<=0){drop(f,c);return;}
    pf_fixture_request r;
    pf_fixture_code code=PF_FIX_DENIED;
    pf_supervisor_reply result={0};
    const pf_supervisor_reply *payload=NULL;
    if(!pf_fixture_decode(in,(size_t)n,&r)){
        code=PF_FIX_MALFORMED;
    }else if(r.op==PF_FIX_ATTACH){
        if(!c->client&&!f->owner.attached){
            c->client=pf_supervisor_attach(&f->owner);
            if(c->client)code=PF_FIX_OK;
        }
    }else if(c->client&&f->owner.attached&&c->client==f->owner.client){
        if(r.op==PF_FIX_STATE)code=PF_FIX_OK;
        else if(r.op==PF_FIX_BEGIN&&!f->cached&&!f->child){
            pf_status_token token;
            if(pf_supervisor_begin(&f->owner,c->client,r.view,&token)){
                f->token=token;
                pid_t child=fork();
                if(child==0)worker(f);
                if(child<0){
                    (void)pf_supervisor_finish(&f->owner,token,PF_CLEANUP_CONFIRMED,PF_STATUS_WORK_FAILED,NULL,NULL);
                    f->token=(pf_status_token){0};
                }else{
                    f->child=child;result.token=token;payload=&result;code=PF_FIX_OK;
                }
            }
        }else if(r.op==PF_FIX_CANCEL){
            if(f->cached&&f->reply.token.client==c->client&&f->reply.token.ticket==r.ticket){
                f->cached=false;code=PF_FIX_OK;
            }else if(f->token.client==c->client&&f->token.ticket==r.ticket&&
                     pf_supervisor_cancel(&f->owner,f->token))code=PF_FIX_OK;
        }else if(r.op==PF_FIX_POLL){
            if(f->cached&&f->reply.token.client==c->client&&f->reply.token.ticket==r.ticket){
                result=f->reply;f->cached=false;payload=&result;code=PF_FIX_RESULT;
            }else if(f->child&&f->token.client==c->client&&f->token.ticket==r.ticket&&
                     (f->owner.phase==PF_SUP_BUSY||f->owner.phase==PF_SUP_DRAINING))code=PF_FIX_PENDING;
        }
    }
    pf_fixture_reply(out,r.op,code,f->owner.phase,f->owner.epoch,c->client,payload);
    if(send(c->fd,out,sizeof out,0)!=(ssize_t)sizeof out)drop(f,c);
}
int main(int argc,char **argv){
    if(argc!=5)return 2;
    int fd[4];
    for(unsigned i=0;i<4;i++){
        fd[i]=descriptor(argv[i+1]);if(fd[i]<0)return 2;
        for(unsigned j=0;j<i;j++)if(fd[i]==fd[j])return 2;
    }
    #if defined(__linux__)
    struct stat64 gate,lease;
    if(pf_fstat64(fd[2],&gate)||pf_fstat64(fd[3],&lease))return 2;
    #else
    struct stat gate,lease;
    if(fstat(fd[2],&gate)||fstat(fd[3],&lease))return 2;
    #endif
    if(!private_channel(fd[0])||!private_channel(fd[1])||
       !S_ISFIFO(gate.st_mode)||!S_ISREG(lease.st_mode)||
       flock(fd[3],LOCK_EX|LOCK_NB))return 2;
    struct sigaction action={.sa_handler=SIG_IGN};
    sigemptyset(&action.sa_mask);
    if(sigaction(SIGPIPE,&action,NULL))return 2;
    fixture f={.channels={{fd[0],0},{fd[1],0}},.gate=fd[2],.lease=fd[3]};
    /* Single private fixture instance. A production epoch must be externally
     * unique across restarts; constant 1 is not a stock authority. */
    if(!pf_supervisor_init(&f.owner,1,true))return 2;
    while(f.channels[0].fd>=0||f.channels[1].fd>=0||f.child){
        reap(&f);
        struct pollfd p[2]={{.fd=f.channels[0].fd,.events=POLLIN},{.fd=f.channels[1].fd,.events=POLLIN}};
        int ready=poll(p,2,20);
        if(ready<0&&errno==EINTR)continue;
        if(ready<0){
            drop(&f,&f.channels[0]);drop(&f,&f.channels[1]);
            /* Still retain the lease while a synthetic child is live. */
            continue;
        }
        for(unsigned i=0;i<2;i++){
            if(p[i].revents&POLLIN)handle(&f,&f.channels[i]);
            else if(p[i].revents&(POLLHUP|POLLERR|POLLNVAL))drop(&f,&f.channels[i]);
        }
    }
    close(f.gate);close(f.lease);
    return f.owner.phase==PF_SUP_QUARANTINED?3:0;
}
