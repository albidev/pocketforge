#define _POSIX_C_SOURCE 200809L
#include "service_tls.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/time.h>
static int tx(void *ctx,const unsigned char *p,size_t n){return (int)send(*(int*)ctx,p,n,MSG_NOSIGNAL);}
static int rx(void *ctx,unsigned char *p,size_t n){return (int)recv(*(int*)ctx,p,n,0);}
int main(int argc,char **argv){
    assert(argc==5);
    unsigned char ca[8192]={0};
    FILE *f=fopen(argv[1],"rb");assert(f);
    size_t n=fread(ca,1,sizeof ca-1,f);assert(n&&feof(f));fclose(f);
    int fd=socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
    struct timeval timeout={5,0};
    assert(!setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout));
    assert(!setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout));
    struct sockaddr_in addr={0};addr.sin_family=AF_INET;addr.sin_port=htons(18443);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!connect(fd,(struct sockaddr*)&addr,sizeof addr));
    pf_service_tls t;pf_service_tls_init(&t);
    int rc=pf_service_tls_connect(&t,argv[2],ca,n+1,&fd,tx,rx,atoi(argv[3]));
    int expected=atoi(argv[4]);
    assert((rc==0)==expected&&t.verified==expected);
    pf_service_tls_free(&t);close(fd);return 0;
}
