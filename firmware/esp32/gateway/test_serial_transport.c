#define _XOPEN_SOURCE 600
#include "serial_transport.h"
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
    int master=posix_openpt(O_RDWR|O_NOCTTY);
    assert(master>=0 && grantpt(master)==0 && unlockpt(master)==0);
    char *path=ptsname(master); assert(path);
    pf_serial s; assert(pf_serial_open(&s,path,500)==0);
    pid_t pid=fork(); assert(pid>=0);
    if(pid==0){
        close(s.fd);
        char cmd[8]; size_t off=0;
        while(off<sizeof cmd){ssize_t n=read(master,cmd+off,sizeof cmd-off);if(n<=0)_exit(2);off+=(size_t)n;}
        if(memcmp(cmd,"HELLO 1\n",8))_exit(3);
        if(write(master,"OK ",3)!=3)_exit(4);
        usleep(10000);
        if(write(master,"1\n",2)!=2)_exit(5);
        sleep(2);_exit(0);
    }
    char reply[32];
    assert(pf_serial_exchange(&s,"HELLO 1\n",reply,sizeof reply)==4);
    assert(!strcmp(reply,"OK 1"));
    assert(pf_serial_exchange(&s,"STATUS\n",reply,sizeof reply)==-1 && s.failed);
    assert(pf_serial_exchange(&s,"STATUS\n",reply,sizeof reply)==-1);
    pf_serial_close(&s);close(master);
    int status;assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    return 0;
}
