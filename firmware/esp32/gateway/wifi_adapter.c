#include "wifi_adapter.h"
#include "provision.h"
#include <string.h>
static void wipe_password(pf_connected_menu *m){
    volatile unsigned char *p=(volatile unsigned char*)&m->password;
    for(size_t i=0;i<sizeof m->password;i++)p[i]=0;
}
static void stop(pf_wifi_adapter *a,pf_connected_menu *m){
    a->phase=0;m->wifi_busy=0;m->wifi_scan_requested=0;
}
void pf_wifi_adapter_step(pf_wifi_adapter *a,pf_client *c,pf_connected_menu *m){
    if(!a||!c||!m)return;
    m->wifi_ready=c->ready&&!c->opened;
    if(m->page!=1||!m->wifi_ready){
        if(m->wifi_reboot_requested){m->wifi_reboot_requested=0;m->wifi_reboot_result=-1;}
        if(m->wifi_save_requested){m->wifi_save_requested=0;m->wifi_save_result=-1;wipe_password(m);}
        if(m->page!=1){wipe_password(m);m->wifi_editor=0;}
        stop(a,m);return;
    }
    if(m->wifi_reboot_requested){
        m->wifi_reboot_requested=0;
        int rc=m->wifi_editor==3&&m->wifi_save_result==1&&!a->phase?pf_provision_reboot(c):-1;
        m->wifi_reboot_result=rc==0?1:rc;
        m->wifi_ready=c->ready&&!c->opened;
        return;
    }
    if(m->wifi_save_requested&&m->wifi_editor==3&&!a->phase){
        m->wifi_save_requested=0;
        int rc=pf_provision_wifi(c,m->selected_ssid,m->password.value);
        wipe_password(m);
        m->wifi_save_result=rc==0?1:rc;
        m->wifi_ready=c->ready&&!c->opened;
        return;
    }
    if(!a->phase){
        if(!m->wifi_scan_requested)return;
        m->wifi_scan_requested=0;m->wifi_selected=0;m->wifi_count=0;m->wifi_focus=0;
        if(pf_wifi_scan_start(c)<0){stop(a,m);return;}
        a->phase=1;a->polls=0;m->wifi_busy=1;return;
    }
    if(a->phase==1){
        int n=pf_wifi_scan_status(c);
        if(n==-2&&++a->polls<60)return;
        if(n<=0){stop(a,m);return;}
        a->count=(unsigned)n;a->next=0;a->phase=2;return;
    }
    if(a->phase!=2||a->count>PF_CONNECTED_AP_MAX||a->next>=a->count){stop(a,m);return;}
    pf_wifi_ap ap;
    if(pf_wifi_scan_get(c,a->next,&ap)<0){stop(a,m);return;}
    pf_connected_ap *dst=&a->staged[a->next++];
    memcpy(dst->ssid,ap.ssid,sizeof dst->ssid);dst->rssi=ap.rssi;dst->auth=ap.auth;
    if(a->next==a->count){
        memcpy(m->aps,a->staged,a->count*sizeof a->staged[0]);
        m->wifi_count=a->count;stop(a,m);
    }
}
