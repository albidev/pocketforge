#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE /* Expose the platform's B115200 termios extension. */
#endif
#include "serial_transport.h"
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
static int64_t ms(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)<0) return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int wait_fd(int fd,short events,int64_t deadline) {
    for(;;){
        int64_t now=ms();
        if(now<0 || now>=deadline) return -1;
        struct pollfd p={fd,events,0};
        int r=poll(&p,1,(int)(deadline-now));
        if(r<0 && errno==EINTR) continue;
        return r>0 && (p.revents&events) && !(p.revents&(POLLERR|POLLNVAL|POLLHUP)) ? 0:-1;
    }
}
int pf_serial_open(pf_serial *s,const char *path,int timeout_ms){
    s->fd=-1;s->failed=1;
    if(!path || timeout_ms<1 || timeout_ms>60000) return -1;
    int fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return -1;
    struct termios t;
    if(tcgetattr(fd,&t)<0) goto fail;
    t.c_iflag=0;t.c_oflag=0;t.c_lflag=0;
    t.c_cflag=CS8|CLOCAL|CREAD;
    t.c_cc[VMIN]=0;t.c_cc[VTIME]=0;
    if(cfsetispeed(&t,B115200)<0 || cfsetospeed(&t,B115200)<0 ||
       tcsetattr(fd,TCSANOW,&t)<0 || tcflush(fd,TCIOFLUSH)<0) goto fail;
    s->fd=fd;s->timeout_ms=timeout_ms;s->failed=0;return 0;
fail: close(fd);return -1;
}
void pf_serial_close(pf_serial *s){
    if(s->fd>=0) close(s->fd);
    s->fd=-1;s->failed=1;
}
int pf_serial_exchange(void *ctx,const char *cmd,char *reply,size_t cap){
    pf_serial *s=ctx;
    if(!s || s->failed || s->fd<0 || !cmd || !reply || cap<2) return -1;
    size_t len=strlen(cmd), off=0;
    if(!len || len>129 || cmd[len-1]!='\n' || memchr(cmd,'\n',len-1)) return -1;
    int64_t start=ms();if(start<0) goto fail;
    int64_t deadline=start+s->timeout_ms;
    while(off<len){
        if(wait_fd(s->fd,POLLOUT,deadline)<0) goto fail;
        ssize_t n=write(s->fd,cmd+off,len-off);
        if(n<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if(n<=0) goto fail;
        off+=(size_t)n;
    }
    off=0;
    for(;;){
        unsigned char c;
        if(wait_fd(s->fd,POLLIN,deadline)<0) goto fail;
        ssize_t n=read(s->fd,&c,1);
        if(n<0 && (errno==EINTR || errno==EAGAIN)) continue;
        if(n!=1) goto fail;
        if(c=='\n'){reply[off]=0;return (int)off;}
        if(c<32 || c>126 || off>=cap-1) goto fail;
        reply[off++]=(char)c;
    }
fail:s->failed=1;return -1;
}

/* Only a fresh handshake may reopen a failed transport. Never replay a command. */
int pf_serial_reconnect_exchange(void *ctx,const char *cmd,char *reply,size_t cap){
    pf_serial_reconnect *r=ctx;
    if(!r||!cmd)return -1;
    if(r->serial.failed||r->serial.fd<0){
        if(strcmp(cmd,"HELLO 1\n"))return -1;
        pf_serial_close(&r->serial);
        if(pf_serial_open(&r->serial,r->path,r->timeout_ms)<0)return -1;
    }
    int previous=r->serial.timeout_ms;
    if(!strncmp(cmd,"SERVICE HEALTH ",15)&&previous<15000)r->serial.timeout_ms=15000;
    int rc=pf_serial_exchange(&r->serial,cmd,reply,cap);
    r->serial.timeout_ms=previous;
    return rc;
}
