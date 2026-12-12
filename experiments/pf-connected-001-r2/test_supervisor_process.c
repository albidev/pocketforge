#define _POSIX_C_SOURCE 200809L
/* Host-only synthetic ownership exercise. No USB, stock files, network or
 * generic executable launching. The child does nothing except wait on a pipe. */
#include "status_supervisor.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static void denied(const char *path){
    int fd=open(path,O_RDWR);assert(fd>=0);
    assert(flock(fd,LOCK_EX|LOCK_NB)==-1&&(errno==EWOULDBLOCK||errno==EAGAIN));
    assert(!close(fd));
}
int main(void){
    char path[]="/tmp/pf-supervisor-fixture.XXXXXX";
    int lease=mkstemp(path);assert(lease>=0&&!flock(lease,LOCK_EX|LOCK_NB));
    int channel[2];assert(!pipe(channel));
    pid_t pid=fork();assert(pid>=0);
    if(!pid){
        close(channel[1]);
        char byte;
        /* Inherited open file description retains the fixture lease. */
        ssize_t n=read(channel[0],&byte,1);
        _exit(n==0?0:1);
    }
    assert(!close(channel[0]));
    pf_status_supervisor s={0};
    assert(pf_supervisor_init(&s,1,true));
    uint64_t a=pf_supervisor_attach(&s);
    pf_status_client c={0};assert(pf_status_client_bind(&c,1,a));
    pf_status_token t,other;
    assert(pf_supervisor_begin(&s,a,PF_POLL_WIFI,&t)&&pf_status_client_arm(&c,t,true,100));
    assert(!pf_status_client_tick(&c,true,true,2100));
    assert(pf_supervisor_cancel(&s,t));
    uint64_t b=pf_supervisor_attach(&s);
    assert(b!=a&&!pf_supervisor_begin(&s,b,PF_POLL_WIFI,&other));
    denied(path);
    int status;
    assert(waitpid(pid,&status,WNOHANG)==0);
    /* Simulate owner dropping its descriptor: the still-live helper keeps
     * the fixture lease, even with no client or supervisor state. */
    assert(!close(lease));denied(path);
    assert(!close(channel[1]));
    const struct timespec delay={0,10000000};
    pid_t done=0;
    for(unsigned i=0;i<500&&done==0;i++){
        done=waitpid(pid,&status,WNOHANG);
        if(done<0&&errno==EINTR)done=0;
        if(!done)nanosleep(&delay,0);
    }
    if(!done){(void)kill(pid,SIGKILL);assert(!"synthetic child did not exit");}
    assert(done==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
    lease=open(path,O_RDWR);assert(lease>=0&&!flock(lease,LOCK_EX|LOCK_NB));
    /* Crash of another synthetic worker is also observable as a terminal
     * wait status; the parent keeps the lease until it has reaped the child. */
    pid=fork();assert(pid>=0);
    if(!pid){for(;;)pause();}
    assert(!kill(pid,SIGKILL));
    denied(path);
    done=0;
    for(unsigned i=0;i<500&&done==0;i++){
        done=waitpid(pid,&status,WNOHANG);
        if(done<0&&errno==EINTR)done=0;
        if(!done)nanosleep(&delay,0);
    }
    assert(done==pid&&WIFSIGNALED(status)&&WTERMSIG(status)==SIGKILL);
    denied(path);
    assert(!close(lease));
    lease=open(path,O_RDWR);assert(lease>=0&&!flock(lease,LOCK_EX|LOCK_NB));
    assert(!close(lease)&&!unlink(path));
    puts("PASS host synthetic process: stalled child, client timeout/reload, inherited lease until child exit, crash and reap");
    return 0;
}
