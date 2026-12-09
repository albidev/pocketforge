#include "native_client.h"
#include "serial_transport.h"
#include <stdio.h>
int main(int argc,char **argv){
    if(argc!=2){fprintf(stderr,"usage: pf-gateway-diag DEVICE\n");return 2;}
    pf_serial s;
    if(pf_serial_open(&s,argv[1],15000)<0){puts("USB unavailable");return 1;}
    pf_client c={pf_serial_exchange,&s,0,0};
    int result=1;
    if(pf_client_hello(&c)<0){puts("Handshake failed");goto done;}
    puts("Gateway detected");
    int status=pf_client_status(&c);
    if(status<0){puts("Status unavailable");goto done;}
    if(!status){puts("Tailnet offline");goto done;}
    puts("Tailnet online");
    int probe=pf_client_probe(&c);
    if(probe==1){puts("Configured TCP endpoint reachable");result=0;}
    else puts(probe==0?"Endpoint unavailable":"Probe protocol error");
done:
    pf_serial_close(&s);return result;
}
