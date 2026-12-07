#include "io_worker.h"
#include "network_status.h"
#include <string.h>
static void wipe(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
static void *run(void *arg){
    pf_io_worker *w=arg;
    pthread_mutex_lock(&w->lock);
    while(!w->stopping){
        while(!w->stopping&&w->state!=1)pthread_cond_wait(&w->wake,&w->lock);
        if(w->stopping)break;
        w->state=2;
        pthread_mutex_unlock(&w->lock);
        if(!w->client->ready && !w->mailbox.wifi_save_requested && !w->mailbox.wifi_reboot_requested && (w->mailbox.page==1||w->mailbox.page==5))
            pf_client_hello(w->client);
        int mutating=w->mailbox.wifi_save_requested||w->mailbox.wifi_reboot_requested;
        pf_wifi_adapter_step(&w->adapter,w->client,&w->mailbox);
        if(w->mailbox.wifi_editor==3||w->mailbox.page==5){
            pf_network_status net;
            w->mailbox.wifi_net_valid=0;
            if(!mutating&&w->client->ready&&pf_network_status_get(w->client,&net)==0){
                w->mailbox.wifi_net_valid=1;
                w->mailbox.wifi_associated=net.associated;
                w->mailbox.wifi_ip_ready=net.ip_ready;
                w->mailbox.wifi_tailnet=net.tailnet;
            }
            w->mailbox.wifi_ready=w->client->ready&&!w->client->opened;
        }
        pthread_mutex_lock(&w->lock);
        w->state=3;
    }
    wipe(&w->mailbox,sizeof w->mailbox);
    pthread_mutex_unlock(&w->lock);
    return NULL;
}
int pf_io_worker_init(pf_io_worker *w,pf_client *client){
    if(!w||!client)return -1;
    memset(w,0,sizeof *w);w->client=client;
    if(pthread_mutex_init(&w->lock,NULL))return -1;
    if(pthread_cond_init(&w->wake,NULL)){pthread_mutex_destroy(&w->lock);return -1;}
    if(pthread_create(&w->thread,NULL,run,w)){
        pthread_cond_destroy(&w->wake);pthread_mutex_destroy(&w->lock);return -1;
    }
    return 0;
}
int pf_io_worker_submit(pf_io_worker *w,const pf_connected_menu *menu){
    if(!w||!menu)return -1;
    if(pthread_mutex_trylock(&w->lock))return 0;
    int rc=0;
    if(!w->state&&!w->stopping){
        w->mailbox=*menu;w->state=1;pthread_cond_signal(&w->wake);rc=1;
    }
    pthread_mutex_unlock(&w->lock);return rc;
}
int pf_io_worker_take(pf_io_worker *w,pf_connected_menu *menu){
    if(!w||!menu)return -1;
    if(pthread_mutex_trylock(&w->lock))return 0;
    int rc=0;
    if(w->state==3){
        *menu=w->mailbox;wipe(&w->mailbox,sizeof w->mailbox);w->state=0;rc=1;
    }
    pthread_mutex_unlock(&w->lock);return rc;
}
void pf_io_worker_destroy(pf_io_worker *w){
    pthread_mutex_lock(&w->lock);w->stopping=1;pthread_cond_signal(&w->wake);
    pthread_mutex_unlock(&w->lock);pthread_join(w->thread,NULL);
    pthread_cond_destroy(&w->wake);pthread_mutex_destroy(&w->lock);
    wipe(w,sizeof *w);
}
