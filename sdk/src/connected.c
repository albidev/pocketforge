#include "pf_connected.h"
#include "pf_qr.h"
#include "pf_widgets.h"
#include "pf_text.h"
#include <stdio.h>
#include <string.h>
static const char *label(pf_conn_state state){
    switch(state){case PF_CONN_UP:return "AVAILABLE";case PF_CONN_DOWN:return "UNAVAILABLE";default:return "UNKNOWN";}
}
void pf_connected_draw(pf_surface *s,const pf_connected *state){
    if(!s)return;
    const pf_connected empty={0};
    if(!state)state=&empty;
    const char *names[]={"ESP32 GATEWAY","TAILNET","TCP ENDPOINT","HERMES"};
    const pf_conn_state values[]={state->gateway,state->tailnet,state->endpoint,state->service};
    pf_clear(s,PF_COLOR_BG);
    pf_header(s,"CONNECTED");
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"NETWORK DIAGNOSTICS",3,PF_COLOR_CONNECTED);
    for(unsigned i=0;i<4;i++){
        int y=pf_list_row(s,i,0);
        pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
        pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,label(values[i]),2,
            values[i]==PF_CONN_UP?PF_COLOR_CONNECTED:PF_COLOR_MUTED);
    }
    pf_footer(s,"REFRESH",0,PF_COLOR_CONNECTED,"ADAPTER REQUIRED");
}

static const char *sections[]={"WI-FI NETWORKS","TAILSCALE","REMOTE SERVICES","SECURITY","DIAGNOSTICS"};
void pf_connected_menu_input(pf_connected_menu *m,pf_action a){
    if(m->page>6)m->page=0;
    if(m->focus>4)m->focus=0;
    if(m->page==1&&m->wifi_editor){
        if(m->wifi_editor==1){
            pf_keyboard_input(&m->password,a);
            if(m->password.result<0){m->wifi_editor=0;pf_keyboard_clear(&m->password);}
            else if(m->password.result>0){
                if(m->password.length>=8)m->wifi_editor=2;
                else m->password.result=0;
            }
        }else if(m->wifi_editor==2){
            if(a==PF_BACK){pf_keyboard_clear(&m->password);m->wifi_editor=0;}
            else if(a==PF_ACCEPT&&m->wifi_ready&&!m->wifi_busy){m->wifi_net_valid=0;m->wifi_reboot_result=0;m->wifi_save_result=0;m->wifi_save_requested=1;m->wifi_editor=3;}
        }else if(m->wifi_editor==3&&a==PF_ACCEPT&&m->wifi_save_result==1&&m->wifi_ready&&!m->wifi_busy&&!m->wifi_reboot_requested&&(m->wifi_reboot_result==0||m->wifi_reboot_result==-1)){
            m->wifi_reboot_result=0;m->wifi_reboot_requested=1;
        }else if(m->wifi_editor==3&&a==PF_BACK&&!m->wifi_save_requested&&!m->wifi_reboot_requested){
            pf_keyboard_clear(&m->password);m->wifi_editor=0;
        }
        return;
    }
    if(m->page==6){
        if(m->profile_request)return;
        if(m->profile_confirm){
            if(a==PF_BACK)m->profile_confirm=0;
            else if(a==PF_ACCEPT){m->profile_confirm=0;m->profile_request=3;m->profile_result=0;}
            return;
        }
        if(a==PF_BACK){m->page=1;return;}
        if(a==PF_UP&&m->profile_focus)m->profile_focus--;
        if(a==PF_DOWN&&m->profile_focus+1<m->profile_count)m->profile_focus++;
        if(a==PF_ACCEPT&&m->profile_valid&&m->profile_focus<m->profile_count){m->profile_request=2;m->profile_result=0;}
        if(a==PF_SEARCH&&m->profile_valid&&m->profile_focus<m->profile_count&&(int)m->profile_focus!=m->profile_active)m->profile_confirm=1;
        return;
    }
    if(m->page==1){
        if(a==PF_SEARCH&&!m->wifi_busy){m->page=6;m->profile_valid=0;m->profile_request=1;m->profile_result=0;m->profile_confirm=0;return;}
        unsigned count=m->wifi_count>PF_CONNECTED_AP_MAX?PF_CONNECTED_AP_MAX:m->wifi_count;
        if(m->wifi_focus>count)m->wifi_focus=0;
        if(a==PF_BACK){m->page=0;m->wifi_scan_requested=0;m->wifi_selected=0;return;}
        if(a==PF_UP&&m->wifi_focus)m->wifi_focus--;
        if(a==PF_DOWN&&m->wifi_focus<count)m->wifi_focus++;
        if(a==PF_ACCEPT&&m->wifi_ready&&!m->wifi_busy){
            if(!m->wifi_focus)m->wifi_scan_requested=1;
            else {
                const pf_connected_ap *ap=&m->aps[m->wifi_focus-1];
                size_t n=0;
                while(n<32&&ap->ssid[n]&&(unsigned char)ap->ssid[n]>=32&&(unsigned char)ap->ssid[n]<=126)n++;
                if(n&&ap->ssid[n]==0&&ap->auth){
                    memcpy(m->selected_ssid,ap->ssid,n+1);
                    pf_keyboard_init(&m->password,63,1);
                    m->wifi_editor=1;
                }
            }
        }
        return;
    }
    if(m->page==2){
        if(a==PF_BACK){
            volatile char *p=m->pairing_url;for(unsigned i=0;i<sizeof m->pairing_url;i++)p[i]=0;
            m->pairing_request=0;m->pairing_result=0;m->page=0;
        }else if(a==PF_ACCEPT&&m->wifi_ready&&!m->pairing_request&&!(m->wifi_net_valid&&m->wifi_tailnet))m->pairing_request=1;
        return;
    }
    if(m->page){if(a==PF_BACK)m->page=0;return;}
    if(a==PF_UP&&m->focus)m->focus--;
    if(a==PF_DOWN&&m->focus<4)m->focus++;
    if(a==PF_ACCEPT){m->page=m->focus+1;if(m->page==5){m->wifi_net_valid=0;m->wifi_ready=0;}}
}
void pf_connected_menu_draw(pf_surface *s,const pf_connected_menu *m,const pf_connected *state){
    (void)state; /* Retain SDK signature; live diagnostics use menu telemetry. */
    if(m->page==6){
        pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"WI-FI PROFILES",3,PF_COLOR_CONNECTED);
        if(m->profile_confirm){
            pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"DELETE SAVED NETWORK?",2,PF_COLOR_TEXT);
            pf_text_draw_fit(s,PF_MARGIN,pf_list_row_y(1),m->profile_ssids[m->profile_focus],2,PF_COLOR_MUTED,32);
            pf_footer(s,"DELETE",1,PF_COLOR_CONNECTED,0);return;
        }
        if(!m->profile_valid){
            pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"LOADING / UNAVAILABLE",2,PF_COLOR_MUTED);
        }else if(!m->profile_count){
            pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"NO SAVED NETWORKS",2,PF_COLOR_MUTED);
        }else{
            unsigned start=pf_list_page_start(m->profile_focus);
            for(unsigned slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<m->profile_count;slot++){
                unsigned i=start+slot;int y=pf_list_row(s,slot,i==m->profile_focus);
                pf_text_draw_fit(s,PF_MARGIN+12,y+5,m->profile_ssids[i],2,PF_COLOR_TEXT,32);
                pf_text_draw(s,PF_MARGIN+12,y+23,(int)i==m->profile_active?"SELECTED":"SAVED",1,PF_COLOR_MUTED);
            }
        }
        pf_footer(s,"SELECT",m->profile_valid&&m->profile_count&&!m->profile_request,PF_COLOR_CONNECTED,m->profile_result==-2?"OUTCOME UNKNOWN":m->profile_result==-1?"REQUEST REFUSED":"Y DELETE");
        return;
    }
    if(m->page==5){
        pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"NETWORK DIAGNOSTICS",3,PF_COLOR_CONNECTED);
        const char *names[]={"ESP32 GATEWAY","WI-FI ASSOCIATION","IP ACQUISITION","TAILNET","TCP ENDPOINT","HERMES"};
        pf_conn_state values[]={m->wifi_ready?PF_CONN_UP:PF_CONN_UNKNOWN,
            m->wifi_net_valid?(m->wifi_associated?PF_CONN_UP:PF_CONN_DOWN):PF_CONN_UNKNOWN,
            m->wifi_net_valid?(m->wifi_ip_ready?PF_CONN_UP:PF_CONN_DOWN):PF_CONN_UNKNOWN,
            m->wifi_net_valid?(m->wifi_tailnet?PF_CONN_UP:PF_CONN_DOWN):PF_CONN_UNKNOWN,
            PF_CONN_UNKNOWN,PF_CONN_UNKNOWN};
        for(unsigned i=0;i<6;i++){
            int y=pf_list_row(s,i,0);
            pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,label(values[i]),2,values[i]==PF_CONN_UP?PF_COLOR_CONNECTED:PF_COLOR_MUTED);
        }
        pf_footer(s,"REFRESH",0,PF_COLOR_CONNECTED,"LIVE STATUS");
        return;
    }
    pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
    if(m->page==1&&m->wifi_editor){
        if(m->wifi_editor==1){pf_keyboard_draw(s,&m->password);return;}
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"CONFIRM WI-FI",3,PF_COLOR_CONNECTED);
        pf_text_draw_fit(s,PF_MARGIN,PF_LIST_Y,m->selected_ssid,2,PF_COLOR_TEXT,32);
        pf_text_draw(s,PF_MARGIN,pf_list_row_y(1),m->wifi_editor==2?"SAVE FOR NEXT BOOT":m->wifi_save_result==1?"SAVED - REBOOT REQUIRED":m->wifi_save_result==-1?"SAVE REJECTED":m->wifi_save_result==-2?"SAVE OUTCOME UNKNOWN":"SAVE REQUESTED",2,PF_COLOR_MUTED);
        if(m->wifi_editor==3&&m->wifi_save_result==1){
            const char *status=m->wifi_reboot_requested?"REBOOT REQUESTED":m->wifi_reboot_result==1?"REBOOT ACKNOWLEDGED":m->wifi_reboot_result==-1?"REBOOT REFUSED":m->wifi_reboot_result==-2?"REBOOT OUTCOME UNKNOWN":"REBOOT TO APPLY";
            pf_text_draw(s,PF_MARGIN,pf_list_row_y(2),status,2,PF_COLOR_MUTED);
            if(m->wifi_reboot_result==1||m->wifi_reboot_result==-2){
                const char *net=!m->wifi_net_valid?"NETWORK UNKNOWN":!m->wifi_associated?"WI-FI OFFLINE":!m->wifi_ip_ready?"WAITING FOR IP":!m->wifi_tailnet?"IP READY - TAILNET OFFLINE":"TAILNET AVAILABLE";
                pf_text_draw(s,PF_MARGIN,pf_list_row_y(3),net,2,PF_COLOR_CONNECTED);
            }
            pf_footer(s,"REBOOT",m->wifi_ready&&!m->wifi_busy&&!m->wifi_reboot_requested&&(m->wifi_reboot_result==0||m->wifi_reboot_result==-1),PF_COLOR_CONNECTED,0);
        }else pf_footer(s,"SAVE",m->wifi_editor==2&&m->wifi_ready&&!m->wifi_busy,PF_COLOR_CONNECTED,0);
        return;
    }
    if(m->page==1){
        unsigned count=m->wifi_count>PF_CONNECTED_AP_MAX?PF_CONNECTED_AP_MAX:m->wifi_count;
        unsigned focus=m->wifi_focus<=count?m->wifi_focus:0;
        unsigned start=pf_list_page_start(focus);
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"WI-FI NETWORKS",3,PF_COLOR_CONNECTED);
        for(unsigned slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<=count;slot++){
            unsigned i=start+slot;
            int y=pf_list_row(s,slot,i==focus);
            if(!i){pf_text_draw(s,PF_MARGIN+12,y+12,m->wifi_busy?"SCANNING...":"SCAN NETWORKS",2,PF_COLOR_CONNECTED);continue;}
            const pf_connected_ap *ap=&m->aps[i-1];
            char ssid[33],signal[24];
            for(unsigned k=0;k<32;k++){
                unsigned char ch=(unsigned char)ap->ssid[k];
                ssid[k]=ch>=32&&ch<=126?(char)ch:ch?'?':0;
            }
            ssid[32]=0;
            snprintf(signal,sizeof signal,"%d DBM",ap->rssi);
            pf_text_draw_fit(s,PF_MARGIN+12,y+5,ssid[0]?ssid:"HIDDEN NETWORK",2,PF_COLOR_TEXT,32);
            pf_text_draw(s,PF_MARGIN+12,y+23,ap->auth?"SECURED":"OPEN",1,PF_COLOR_MUTED);
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,signal,2,PF_COLOR_MUTED);
        }
        pf_list_hint(s,focus,count+1,0);
        pf_footer(s,focus?"SELECT":"SCAN",m->wifi_ready&&!m->wifi_busy,PF_COLOR_CONNECTED,
                  m->wifi_ready?m->wifi_busy?"SCAN IN PROGRESS":"Y SAVED PROFILES":"ADAPTER REQUIRED");
        return;
    }
    if(m->page==2){
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"TAILSCALE PAIRING",3,PF_COLOR_CONNECTED);
        if(m->wifi_net_valid&&m->wifi_tailnet)
            pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"TAILNET AVAILABLE",2,PF_COLOR_CONNECTED);
        else if(m->pairing_url[0]){
            if(pf_qr_draw(s,160,100,320,m->pairing_url)<0)
                pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"QR UNAVAILABLE",2,PF_COLOR_MUTED);
        }else pf_text_draw(s,PF_MARGIN,PF_LIST_Y,m->pairing_result<0?"LOGIN UNAVAILABLE":"REQUEST LOGIN",2,PF_COLOR_MUTED);
        pf_footer(s,"LOGIN",m->wifi_ready&&!m->pairing_request&&!(m->wifi_net_valid&&m->wifi_tailnet),PF_COLOR_CONNECTED,0);
        return;
    }
    if(m->page>=2&&m->page<=4){
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,sections[m->page-1],3,PF_COLOR_CONNECTED);
        pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"CONFIGURATION ADAPTER REQUIRED",2,PF_COLOR_MUTED);
        pf_footer(s,"SELECT",0,PF_COLOR_CONNECTED,"NOT CONNECTED");
        return;
    }
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"SETTINGS",3,PF_COLOR_CONNECTED);
    for(unsigned i=0;i<5;i++){
        int y=pf_list_row(s,i,i==m->focus);
        pf_text_draw(s,PF_MARGIN+12,y+12,sections[i],2,PF_COLOR_TEXT);
    }
    pf_footer(s,"SELECT",1,PF_COLOR_CONNECTED,0);
}
