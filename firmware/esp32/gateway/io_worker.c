#include "io_worker.h"
#ifdef PF_SECURE_CLIENT
#include "secure_provision.h"
#endif
#include "network_status.h"
#include "profile_client.h"
#include "pairing.h"
#include "service_client.h"
#include <string.h>
static void wipe(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
static void profiles_step(pf_client *c,pf_connected_menu *m){
    int op=m->profile_request;
    m->profile_request=0;
    if(op==2||op==3){
        int rc=-1;
        if(m->profile_valid&&m->profile_focus<m->profile_count)
            rc=op==2?pf_profile_select(c,m->profile_focus):pf_profile_delete(c,m->profile_focus);
        m->profile_result=rc==0?1:rc;
        m->profile_valid=0;
        if(op==2&&rc==0){
            memcpy(m->selected_ssid,m->profile_ssids[m->profile_focus],sizeof m->selected_ssid);
            m->page=1;m->wifi_editor=3;m->wifi_save_result=1;m->wifi_reboot_result=0;
        }
        return;
    }
    if(!op&&m->profile_valid&&c->ready)return;
    unsigned count=0;int active=-1;char names[8][33]={{0}};
    m->profile_valid=0;
    if(pf_profile_list(c,&count,&active)<0)return;
    for(unsigned i=0;i<count;i++)if(pf_profile_get(c,i,names[i])<0)return;
    memcpy(m->profile_ssids,names,sizeof names);
    m->profile_count=count;m->profile_active=active;m->profile_valid=1;
    if(m->profile_focus>=count)m->profile_focus=0;
}
static void services_step(pf_client *c,pf_connected_menu *m){
    int op=m->service_request;m->service_request=0;
    if(op==5){
        pf_health_result health=PF_HEALTH_UNKNOWN;
        int rc=-1;
        if(m->service_valid&&m->service_focus<m->service_count)
            rc=pf_service_client_health(c,m->service_ids[m->service_focus],&health);
        m->service_health=(int)health;m->service_result=rc?rc:1;
        return;
    }
    if(op==2||op==3||op==4){
        m->service_health=0;
        int rc=-1;pf_service_profile p={0};
        if(op==2&&m->service_valid&&m->service_focus<m->service_count){
            rc=pf_service_client_get(c,m->service_focus,&p);
            if(!rc){
                memcpy(m->service_edit.id,p.id,sizeof p.id);
                memcpy(m->service_edit.name,p.name,sizeof p.name);
                memcpy(m->service_edit.host,p.host,sizeof p.host);
                memcpy(m->service_edit.ip,p.ip,sizeof p.ip);
                memcpy(m->service_edit.path,p.path,sizeof p.path);
                memcpy(m->service_edit.credential_ref,p.credential_ref,sizeof p.credential_ref);
                m->service_edit.port=p.port;m->service_mode=1;m->service_field=1;
            }
        }else if(op==3&&m->service_edit.port<=65535){
            memcpy(p.id,m->service_edit.id,sizeof p.id);
            memcpy(p.name,m->service_edit.name,sizeof p.name);
            memcpy(p.host,m->service_edit.host,sizeof p.host);
            memcpy(p.ip,m->service_edit.ip,sizeof p.ip);
            memcpy(p.path,m->service_edit.path,sizeof p.path);
            memcpy(p.credential_ref,m->service_edit.credential_ref,sizeof p.credential_ref);
            p.port=(uint16_t)m->service_edit.port;
            rc=pf_service_client_save(c,&p);
        }else if(op==4&&m->service_valid&&m->service_focus<m->service_count)
            rc=pf_service_client_delete(c,m->service_ids[m->service_focus]);
        m->service_result=rc?rc:1;
        if(op!=2)m->service_valid=0;
        return;
    }
    if(!op&&m->service_valid&&c->ready)return;
    m->service_valid=0;m->service_health=0;
    unsigned count=0;char ids[8][24]={{0}},names[8][40]={{0}};
    if(pf_service_client_list(c,&count)<0)return;
    for(unsigned i=0;i<count;i++){
        pf_service_profile p;
        if(pf_service_client_get(c,i,&p)<0)return;
        memcpy(ids[i],p.id,sizeof p.id);memcpy(names[i],p.name,sizeof p.name);
    }
    memcpy(m->service_ids,ids,sizeof ids);memcpy(m->service_names,names,sizeof names);
    m->service_count=count;m->service_valid=1;
    if(m->service_focus>=count)m->service_focus=0;
}
static void *run(void *arg){
    pf_io_worker *w=arg;
    pthread_mutex_lock(&w->lock);
    while(!w->stopping){
        while(!w->stopping&&w->state!=1)pthread_cond_wait(&w->wake,&w->lock);
        if(w->stopping)break;
        w->state=2;
        pthread_mutex_unlock(&w->lock);
        if(!w->client->ready && !w->mailbox.wifi_save_requested && !w->mailbox.wifi_reboot_requested && w->mailbox.profile_request!=2 && w->mailbox.profile_request!=3 && w->mailbox.service_request!=3 && w->mailbox.service_request!=4 && (w->mailbox.page==3||w->mailbox.page==1||w->mailbox.page==5||w->mailbox.page==6||w->mailbox.page==2))
            pf_client_hello(w->client);
        int mutating=w->mailbox.wifi_save_requested||w->mailbox.wifi_reboot_requested;
        if(w->secure_request){
            int rc=-1;
#ifdef PF_SECURE_CLIENT
            rc=pf_secure_provision_wifi(w->client,w->mailbox.selected_ssid,w->mailbox.password.value,w->owner_key);
#endif
            wipe(w->owner_key,sizeof w->owner_key);
            wipe(&w->mailbox.password,sizeof w->mailbox.password);
            w->secure_request=0;
            w->mailbox.wifi_save_requested=0;
            w->mailbox.wifi_save_result=rc==0?1:rc;
            w->mailbox.wifi_ready=w->client->ready&&!w->client->opened;
        }else pf_wifi_adapter_step(&w->adapter,w->client,&w->mailbox);
        if(w->mailbox.page==3){services_step(w->client,&w->mailbox);w->mailbox.wifi_ready=w->client->ready&&!w->client->opened;}
        if(w->mailbox.page==6)profiles_step(w->client,&w->mailbox);
        if(w->mailbox.wifi_editor==3||w->mailbox.page==5||w->mailbox.page==2){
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
        if(w->mailbox.page==2){
            if(w->mailbox.pairing_request){
                w->mailbox.pairing_request=0;
                int rc=pf_pairing_url(w->client,w->mailbox.pairing_url);
                w->mailbox.pairing_result=rc==0?1:rc;
            }
            if(!w->client->ready||(w->mailbox.wifi_net_valid&&w->mailbox.wifi_tailnet)){
                wipe(w->mailbox.pairing_url,sizeof w->mailbox.pairing_url);
                w->mailbox.pairing_result=0;
            }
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
int pf_io_worker_submit_secure(pf_io_worker *w,const pf_connected_menu *menu,unsigned char key[32]){
#ifndef PF_SECURE_CLIENT
    (void)w;(void)menu;(void)key;return -1;
#else
    if(!w||!menu||!key||menu->page!=1||menu->wifi_editor!=3||!menu->wifi_save_requested)return -1;
    if(pthread_mutex_trylock(&w->lock))return 0;
    int rc=0;
    if(!w->state&&!w->stopping){
        w->mailbox=*menu;memcpy(w->owner_key,key,32);wipe(key,32);
        w->secure_request=1;w->state=1;pthread_cond_signal(&w->wake);rc=1;
    }
    pthread_mutex_unlock(&w->lock);return rc;
#endif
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
