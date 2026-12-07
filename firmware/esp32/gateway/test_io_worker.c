#define _POSIX_C_SOURCE 200809L
#include "io_worker.h"
#include <assert.h>
#include <string.h>
#include <time.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    (void)ctx;assert(!strcmp(cmd,"SCAN START\n"));assert(cap>7);
    memcpy(r,"OK SCAN",7);return 7;
}
int main(void){
    pf_client c={exchange,NULL,1,0};pf_io_worker w;
    pf_connected_menu m={0};m.page=1;m.wifi_scan_requested=1;
    assert(!pf_io_worker_init(&w,&c));
    struct timespec delay={0,1000000};int rc=0;
    for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_submit(&w,&m);if(!rc)nanosleep(&delay,NULL);}
    assert(rc==1);assert(pf_io_worker_submit(&w,&m)==0);
    rc=0;
    for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_take(&w,&m);if(!rc)nanosleep(&delay,NULL);}
    assert(rc==1&&m.wifi_busy&&!m.wifi_scan_requested);
    pf_io_worker_destroy(&w);return 0;
}
