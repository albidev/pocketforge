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
#ifdef PF_SECURE_CLIENT
#include "device_proof.h"
#include <stdio.h>
typedef struct {unsigned char proof[32];int calls,saves,fail;} secure_mock;
static int secure_exchange(void *ctx,const char *cmd,char *r,size_t cap){
    secure_mock *m=ctx;m->calls++;
    assert(!strstr(cmd,"Example123"));
    const char *v="OK VAULT";char response[75];
    if(!strcmp(cmd,"CFG MODE\n"))v="CFG PROTECTED";
    else if(!strcmp(cmd,"VAULT STATUS\n"))v="VAULT PROTECTED";
    else if(!strncmp(cmd,"VAULT CHALLENGE2 ",17)){
        unsigned char key[32],client[32],device[32];memset(key,42,32);memset(device,1,32);
        for(unsigned i=0;i<32;i++){unsigned x;assert(sscanf(cmd+17+2*i,"%2x",&x)==1);client[i]=(unsigned char)x;}
        assert(!pf_device_proof(key,client,device,m->proof));
        memcpy(response,"CHALLENGE ",10);for(unsigned i=0;i<32;i++)snprintf(response+10+2*i,3,"%02x",device[i]);v=response;
    }else if(!strcmp(cmd,"VAULT PROOF2\n")){
        memcpy(response,"PROOF ",6);for(unsigned i=0;i<32;i++)snprintf(response+6+2*i,3,"%02x",m->proof[i]);v=response;
    }
    else if(!strcmp(cmd,"VAULT SAVE\n")){m->saves++;if(m->fail)return -1;}
    else assert(!strncmp(cmd,"VAULT BEGIN ",12)||!strncmp(cmd,"VAULT DATA ",11));
    size_t n=strlen(v);assert(n<cap);memcpy(r,v,n);return (int)n;
}
static void secure_regression(void){
    for(int fail=0;fail<2;fail++){
        secure_mock mock={0};mock.fail=fail;
        pf_client c={secure_exchange,&mock,1,0};pf_io_worker w;
        pf_connected_menu m={0};m.page=1;m.wifi_editor=3;m.wifi_save_requested=1;
        strcpy(m.selected_ssid,"Home");strcpy(m.password.value,"Example123");
        unsigned char key[32];memset(key,42,sizeof key);
        assert(!pf_io_worker_init(&w,&c));
        struct timespec delay={0,1000000};int rc=0;
        for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_submit_secure(&w,&m,key);if(!rc)nanosleep(&delay,NULL);}
        assert(rc==1);
        for(unsigned i=0;i<sizeof key;i++)assert(!key[i]);
        rc=0;
        for(int i=0;i<2000&&!rc;i++){rc=pf_io_worker_take(&w,&m);if(!rc)nanosleep(&delay,NULL);}
        assert(rc==1&&mock.saves==1&&!m.wifi_save_requested&&m.wifi_save_result==(fail?-2:1));
        for(unsigned i=0;i<sizeof w.owner_key;i++)assert(!w.owner_key[i]);
        for(unsigned i=0;i<sizeof m.password.value;i++)assert(!m.password.value[i]);
        pf_io_worker_destroy(&w);
    }
}
#endif
int main(void){
#ifdef PF_SECURE_CLIENT
    secure_regression();
#endif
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
