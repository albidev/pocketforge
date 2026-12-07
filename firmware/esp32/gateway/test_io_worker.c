#define _POSIX_C_SOURCE 200809L
#include "io_worker.h"
#include <assert.h>
#include <string.h>
#include <time.h>
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    (void)ctx;assert(!strcmp(cmd,"SCAN START\n"));assert(cap>7);
    memcpy(r,"OK SCAN",7);return 7;
}
typedef struct {unsigned deletes,lists;int fail;} service_mock;
static int service_exchange(void *ctx,const char *cmd,char *r,size_t cap){
    service_mock *m=ctx;
    const char *reply;
    if(!strcmp(cmd,"SERVICE DELETE hermes\n")){
        m->deletes++;if(m->fail)return -1;reply="OK SERVICE";
    }else if(!strcmp(cmd,"SERVICE LIST\n")){m->lists++;reply="SERVICES 0";}
    else if(!strcmp(cmd,"HELLO 1\n"))reply="PFG1 HELLO 1";
    else {assert(0);return -1;}
    size_t n=strlen(reply);assert(n<cap);memcpy(r,reply,n);return (int)n;
}
static void cycle(pf_io_worker *w,pf_connected_menu *m){
    struct timespec delay={0,1000000};int rc=0;
    for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_submit(w,m);if(!rc)nanosleep(&delay,NULL);}
    assert(rc==1);rc=0;
    for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_take(w,m);if(!rc)nanosleep(&delay,NULL);}
    assert(rc==1);
}
static void service_regression(void){
    service_mock mock={0};pf_client c={service_exchange,&mock,1,0};pf_io_worker w;
    pf_connected_menu m={0};m.page=3;m.service_valid=1;m.service_count=1;
    strcpy(m.service_ids[0],"hermes");m.service_request=4;
    assert(!pf_io_worker_init(&w,&c));
    cycle(&w,&m);
    assert(mock.deletes==1&&!m.service_request&&m.service_result==1&&!m.service_valid);
    cycle(&w,&m);
    assert(mock.deletes==1&&mock.lists==1&&m.service_valid&&!m.service_count);
    m.service_count=1;m.service_request=4;strcpy(m.service_ids[0],"hermes");mock.fail=1;
    cycle(&w,&m);
    assert(mock.deletes==2&&!m.service_request&&m.service_result==-2&&!m.service_valid);
    pf_io_worker_destroy(&w);
}
int main(void){
    service_regression();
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
