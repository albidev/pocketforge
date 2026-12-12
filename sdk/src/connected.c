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

static const char *usb_label(pf_usb_state state){
    switch(state){
    case PF_USB_PRESENT:return "PRESENT";
    case PF_USB_ABSENT:return "NOT FOUND";
    case PF_USB_UNKNOWN:return "UNKNOWN";
    case PF_USB_UNAVAILABLE:return "UNAVAILABLE";
    default:return "NOT TESTED";
    }
}
static const char *sections[]={"WI-FI NETWORKS","TAILSCALE","REMOTE SERVICES","SECURITY","DIAGNOSTICS"};
static const char *service_labels[]={"ID","NAME","TLS HOST","TAILNET IP","PORT","PATH","CREDENTIAL REF","SAVE"};
static char *service_value(pf_connected_menu *m,unsigned i,size_t *cap){
    switch(i){
    case 0:*cap=sizeof m->service_edit.id;return m->service_edit.id;
    case 1:*cap=sizeof m->service_edit.name;return m->service_edit.name;
    case 2:*cap=sizeof m->service_edit.host;return m->service_edit.host;
    case 3:*cap=sizeof m->service_edit.ip;return m->service_edit.ip;
    case 5:*cap=sizeof m->service_edit.path;return m->service_edit.path;
    case 6:*cap=sizeof m->service_edit.credential_ref;return m->service_edit.credential_ref;
    default:*cap=0;return NULL;
    }
}
static void service_input(pf_connected_menu *m,pf_action a){
    if(m->service_request)return;
    if(m->service_mode==2){
        pf_keyboard_input(&m->service_keyboard,a);
        if(m->service_keyboard.result>0){
            size_t cap;char *v=service_value(m,m->service_field,&cap);
            if(v&&m->service_keyboard.length<cap){memset(v,0,cap);memcpy(v,m->service_keyboard.value,m->service_keyboard.length);}
            else if(m->service_field==4){
                unsigned port=0;int valid=m->service_keyboard.length>0;
                for(unsigned i=0;i<m->service_keyboard.length;i++){char ch=m->service_keyboard.value[i];if(ch<'0'||ch>'9'){valid=0;break;}port=port*10+(unsigned)(ch-'0');}
                if(valid&&port&&port<=65535)m->service_edit.port=port;
            }
        }
        if(m->service_keyboard.result){pf_keyboard_clear(&m->service_keyboard);m->service_mode=1;}
        return;
    }
    if(m->service_mode==3){
        if(a==PF_BACK)m->service_mode=0;
        else if(a==PF_ACCEPT){m->service_mode=0;m->service_request=4;m->service_result=0;}
        return;
    }
    if(m->service_mode==1){
        if(a==PF_BACK){m->service_mode=0;return;}
        if(a==PF_UP&&m->service_field)m->service_field--;
        if(a==PF_DOWN&&m->service_field<7)m->service_field++;
        if(a==PF_ACCEPT){
            if(m->service_field==7){m->service_request=3;m->service_result=0;m->service_mode=0;return;}
            size_t cap;char *v=service_value(m,m->service_field,&cap);
            if(m->service_field==0&&m->service_edit.id[0])return;
            if(v&&strlen(v)>63)return;
            unsigned limit=v?(unsigned)(cap-1):5;if(limit>63)limit=63;
            pf_keyboard_init(&m->service_keyboard,limit,0);
            char port[6];if(!v){snprintf(port,sizeof port,"%u",m->service_edit.port%100000);v=port;}
            for(size_t i=0;v[i];i++)pf_keyboard_insert(&m->service_keyboard,v[i]);
            m->service_mode=2;
        }
        return;
    }
    if(a==PF_BACK){m->service_health=0;m->page=0;return;}
    if(a==PF_UP&&m->service_focus){m->service_focus--;m->service_health=0;m->service_result=0;}
    if(a==PF_DOWN&&m->service_focus<m->service_count){m->service_focus++;m->service_health=0;m->service_result=0;}
    if(!m->service_valid)return;
    if(a==PF_ACCEPT){
        if(m->service_focus==m->service_count&&m->service_count<8){memset(&m->service_edit,0,sizeof m->service_edit);m->service_edit.port=443;strcpy(m->service_edit.path,"/");m->service_field=0;m->service_mode=1;}
        else if(m->service_focus<m->service_count){m->service_request=2;m->service_result=0;}
    }
    if(a==PF_SEARCH&&m->service_focus<m->service_count)m->service_mode=3;
    if(a==PF_RIGHT&&m->service_focus<m->service_count){m->service_request=5;m->service_health=0;m->service_result=0;}
}
void pf_connected_menu_input(pf_connected_menu *m,pf_action a){
    if(m->page>(m->usb_discovery_only?9u:6u))m->page=0;
    if(m->focus>4)m->focus=0;
    if(m->usb_discovery_only){
        if(m->page>=7){
            if(a==PF_BACK){m->page=m->page==9?7:0;m->usb_refresh_requested=0;memset(&m->usb,0,sizeof m->usb);m->status_ui=(pf_status_ui){0};}
            else if(a==PF_ACCEPT){memset(&m->usb,0,sizeof m->usb);m->usb_refresh_requested=1;m->status_ui=(pf_status_ui){0};}
            else if((m->page==7&&a==PF_RIGHT)||(m->page==9&&a==PF_LEFT)){
                m->page=m->page==7?9:7;m->usb_refresh_requested=0;memset(&m->usb,0,sizeof m->usb);m->status_ui=(pf_status_ui){0};
            }
            return;
        }
        if(m->page==5){
            if(a==PF_BACK){m->page=0;m->usb_refresh_requested=0;m->usb_detail_page=0;}
            else if(a==PF_ACCEPT)m->usb_refresh_requested=1;
            else if(a==PF_LEFT&&m->usb_detail_page)m->usb_detail_page--;
            else if(a==PF_RIGHT&&m->usb_detail_page<4)m->usb_detail_page++;
            if(a==PF_LEFT||a==PF_RIGHT){
                m->usb.usbfs_node_match=PF_USB_UNTESTED;
                m->usb.usbfs_open=PF_USB_UNTESTED;
                m->usb.usbfs_header_match=PF_USB_UNTESTED;
                m->usb.usbfs_closed=PF_USB_UNTESTED;
                m->usb.usbfs_live_descriptor=PF_USB_UNTESTED;
                m->usb.led_interface=PF_USB_UNTESTED;
                m->usb.led_claim=PF_USB_UNTESTED;
                m->usb.led_request=PF_USB_UNTESTED;
                m->usb.led_ack=PF_USB_UNTESTED;
                m->usb.led_release=PF_USB_UNTESTED;
                m->usb.led_detail=PF_LED_DETAIL_NONE;
            }
            return;
        }
        m->page=0;
        if(a==PF_UP&&m->focus)m->focus--;
        if(a==PF_DOWN&&m->focus<4)m->focus++;
        if(a==PF_ACCEPT&&m->focus==4){m->page=5;m->usb_detail_page=0;m->usb_refresh_requested=1;}
        else if(a==PF_ACCEPT&&m->focus<2){
            m->page=m->focus==0?7:8;m->usb_refresh_requested=0;memset(&m->usb,0,sizeof m->usb);m->status_ui=(pf_status_ui){0};
        }
        return;
    }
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
    if(m->page==3){service_input(m,a);return;}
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
static const char *detail_ip(uint32_t ip,char out[16]){
    if(!ip)return "UNKNOWN";
    snprintf(out,16,"%u.%u.%u.%u",(unsigned)(ip>>24),(unsigned)((ip>>16)&255u),
             (unsigned)((ip>>8)&255u),(unsigned)(ip&255u));
    return out;
}
static const char *detail_auth(unsigned auth){
    switch(auth){case 0:return "OPEN";case 1:return "WPA2-PSK";case 2:return "WPA3-PSK";
        case 3:return "WPA2/WPA3";case 4:return "OTHER";default:return "UNKNOWN";}
}
void pf_connected_menu_draw(pf_surface *s,const pf_connected_menu *m,const pf_connected *state){
    (void)state; /* Retain SDK signature; live diagnostics use menu telemetry. */
    if(m->usb_discovery_only&&m->page>=7&&m->page<=9){
        pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
        pf_status_ui_phase phase=m->status_ui.phase;
        int valid=m->usb.net_result==PF_NET_VALID;
        /* Never display old details or a LIVE label after expiry or invalid input. */
        if(phase==PF_STATUS_UI_LIVE&&(!valid||m->status_ui.sample_age_s>=15))
            phase=PF_STATUS_UI_STALE;
        int manual_busy=phase==PF_STATUS_UI_MANUAL_READING||phase==PF_STATUS_UI_MANUAL_DRAINING;
        int manual_failed=phase==PF_STATUS_UI_MANUAL_FAILED;
        int automatic=phase!=PF_STATUS_UI_MANUAL&&!manual_busy&&!manual_failed;
        if((automatic&&phase!=PF_STATUS_UI_LIVE)||manual_busy||manual_failed)valid=0;
        const char *names[7],*values[7];unsigned count=0;
        const char *assoc=label(valid?m->usb.net.associated:PF_CONN_UNKNOWN);
        const char *ip=label(valid?m->usb.net.ip:PF_CONN_UNKNOWN);
        const char *tail=label(valid?m->usb.net.tailnet:PF_CONN_UNKNOWN);
        const char *gateway=label(valid?PF_CONN_UP:PF_CONN_UNKNOWN);
        char address[16],router[16],mask[16],dns[16],signal[16];
        const char *heading;
        if(m->page==9){
            heading="WI-FI DETAILS";count=7;
            const pf_wifi_detail *d=&m->usb.wifi_detail;
            names[0]="IP ADDRESS";values[0]=detail_ip(valid?d->ip:0,address);
            names[1]="GATEWAY";values[1]=detail_ip(valid?d->gateway:0,router);
            names[2]="SUBNET MASK";values[2]=detail_ip(valid?d->mask:0,mask);
            names[3]="MAIN DNS";values[3]=detail_ip(valid?d->dns:0,dns);
            names[4]="SIGNAL";values[4]="UNKNOWN";
            if(valid&&d->rssi<=127){snprintf(signal,sizeof signal,"-%u DBM",d->rssi);values[4]=signal;}
            names[5]="SECURITY";values[5]=valid?detail_auth(d->auth):"UNKNOWN";
            names[6]="WI-FI ASSOCIATION";values[6]=assoc;
        }else if(m->page==8){
            heading="TAILSCALE STATUS";count=6;
            names[0]="TAILNET";values[0]=tail;
            names[1]="TAILNET IP";values[1]="NOT REPORTED";
            names[2]="WI-FI LINK";values[2]=assoc;
            names[3]="IP ACQUISITION";values[3]=ip;
            names[4]="USB CANDIDATE";values[4]=usb_label((automatic||manual_busy||manual_failed)&&!valid?PF_USB_UNKNOWN:m->usb.candidate);
            names[5]="GATEWAY RESPONSE";values[5]=gateway;
        }else{
            heading="WI-FI STATUS";count=6;
            names[0]="WI-FI ASSOCIATION";values[0]=assoc;
            names[1]="IP ACQUISITION";values[1]=ip;
            names[2]="NETWORK NAME";values[2]="NOT REPORTED";
            names[3]="TAILNET";values[3]=tail;
            names[4]="USB CANDIDATE";values[4]=usb_label(automatic&&!valid?PF_USB_UNKNOWN:m->usb.candidate);
            names[5]="GATEWAY RESPONSE";values[5]=gateway;
        }
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,heading,3,PF_COLOR_CONNECTED);
        const char *phase_label="";
        switch(phase){
            case PF_STATUS_UI_WAITING:phase_label="WAITING";break;
            case PF_STATUS_UI_REFRESHING:phase_label="REFRESHING";break;
            case PF_STATUS_UI_LIVE:phase_label="LIVE";break;
            case PF_STATUS_UI_STALE:phase_label="STALE";break;
            case PF_STATUS_UI_PAUSED:phase_label="PAUSED";break;
            case PF_STATUS_UI_MANUAL_READING:phase_label="READING";break;
            case PF_STATUS_UI_MANUAL_DRAINING:phase_label="DRAINING";break;
            case PF_STATUS_UI_MANUAL_FAILED:phase_label=m->usb.net_result==PF_NET_PREPARED?"USB READY":"READ FAILED";break;
            case PF_STATUS_UI_SESSION_ENDED:phase_label="AUTO ENDED";break;
            case PF_STATUS_UI_MANUAL:break;
            default:phase_label="UNKNOWN";break;
        }
        if(automatic||manual_busy||manual_failed)pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,PF_LIST_TITLE_Y+6,
            phase_label,2,phase==PF_STATUS_UI_LIVE?PF_COLOR_GAMING:PF_COLOR_MUTED);
        for(unsigned i=0;i<count;i++){
            int y=pf_list_row(s,i,0);
            pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,values[i],2,PF_COLOR_MUTED);
        }
        const char *hint="A TO READ / STATUS ONLY";
        switch(m->usb.net_result){
            case PF_NET_VALID:hint="LAST SAMPLE / A TO REFRESH";break;
            case PF_NET_UNAVAILABLE:hint="NO VERIFIED USB SESSION";break;
            case PF_NET_PREPARED:hint="RX QUIET / A TO REFRESH";break;
            case PF_NET_PREP_LIMIT:hint="RX PREP LIMIT";break;
            case PF_NET_IO_ERROR:hint="USB I/O UNKNOWN";break;
            case PF_NET_INVALID_REPLY:hint="INVALID STATUS REPLY";break;
            case PF_NET_CLEANUP_UNKNOWN:hint="CLEANUP UNKNOWN";break;
            case PF_NET_UNSUPPORTED:hint="DETAILS NOT SUPPORTED BY FIRMWARE";break;
            default:break;
        }
        if(count<7)pf_text_draw(s,PF_MARGIN,pf_list_row_y(6),"ESP32 REPORTED / NO R36S NETWORK",1,PF_COLOR_MUTED);
        if(automatic){
            char age[32];
            const char *right="NO FRESH SAMPLE";
            switch(phase){
                case PF_STATUS_UI_LIVE:
                    hint="AUTO REFRESH: 5S / A REFRESH";
                    snprintf(age,sizeof age,"LAST UPDATE: %uS AGO",m->status_ui.sample_age_s);
                    right=age;break;
                case PF_STATUS_UI_WAITING:hint="WAITING FOR STATUS";break;
                case PF_STATUS_UI_REFRESHING:hint="READING STATUS";break;
                case PF_STATUS_UI_STALE:hint="STALE DATA / A TO REFRESH";break;
                case PF_STATUS_UI_PAUSED:hint="AUTO PAUSED / A TO REFRESH";break;
                case PF_STATUS_UI_SESSION_ENDED:hint="SESSION ENDED / A THEN Y";break;
                default:hint="STATUS UNKNOWN / A TO REFRESH";break;
            }
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,PF_LIST_HINT_Y,right,1,PF_COLOR_MUTED);
        }
        if(manual_busy)hint=phase==PF_STATUS_UI_MANUAL_DRAINING?"WAIT FOR READ TO FINISH / DO NOT EXIT":"MANUAL READ / B CANCEL / DO NOT EXIT";
        if(manual_failed){
            switch(m->usb.net_result){
                case PF_NET_PREPARED:hint="BUFFER CLEARED / A TO READ";break;
                case PF_NET_PREP_LIMIT:hint="USB BUFFER LIMIT / A TO RETRY";break;
                case PF_NET_PREP_RETRY_LIMIT:hint="USB PREP RETRY LIMIT / A TO RETRY";break;
                case PF_NET_IO_ERROR:hint="USB I/O ERROR / A TO RETRY";break;
                case PF_NET_INVALID_REPLY:hint="INVALID REPLY / A TO RETRY";break;
                case PF_NET_CLEANUP_UNKNOWN:hint="USB CLEANUP UNKNOWN / STOP";break;
                case PF_NET_UNAVAILABLE:hint="USB NOT VERIFIED / A TO RETRY";break;
                case PF_NET_UNSUPPORTED:hint="DETAILS NOT SUPPORTED";break;
                default:hint="NO VALID SAMPLE / A TO RETRY";break;
            }
        }
        pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,hint,1,PF_COLOR_MUTED);
        if(manual_busy)pf_footer_actions(s,"REFRESH",0,PF_COLOR_CONNECTED,"CANCEL","READ IN PROGRESS");
        else {
            const char *reason=m->page==7?"RIGHT DETAILS":m->page==9?"LEFT STATUS":"LOCAL STATUS ONLY";
#if defined(PF_R2_CONTINUOUS_POLL)
            if(m->status_session_mode==1)reason=m->page==7?"RIGHT DETAILS / Y START AUTO":m->page==9?"LEFT STATUS / Y START AUTO":"Y START AUTO";
#elif defined(PF_R2_WALK_TEST)
            if(m->status_session_mode==1)reason=m->page==7?"RIGHT DETAILS / Y AUTO 5 MIN":m->page==9?"LEFT STATUS / Y AUTO 5 MIN":"Y START AUTO (5 MIN)";
#else
            if(m->status_session_mode==1)reason=m->page==7?"RIGHT DETAILS / Y AUTO 60S":m->page==9?"LEFT STATUS / Y AUTO 60S":"Y START AUTO (60S)";
#endif
            else if(m->status_session_mode==2)reason=m->page==7?"RIGHT DETAILS / Y STOP AUTO":m->page==9?"LEFT STATUS / Y STOP AUTO":"Y STOP AUTO";
            pf_footer(s,"REFRESH",1,PF_COLOR_CONNECTED,reason);
        }
        return;
    }
    if(m->usb_discovery_only&&m->page==5){
        pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
        if(m->usb_detail_page==4){
            pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"ESP32 LED LAB",3,PF_COLOR_CONNECTED);
            const char *names[]={"CDC DATA INTERFACE","LIVE USB DESCRIPTOR","INTERFACE CLAIM","LED REQUEST","FIRMWARE ACK","INTERFACE RELEASE","HANDLE CLOSED"};
            const pf_usb_state values[]={m->usb.led_interface,m->usb.usbfs_live_descriptor,m->usb.led_claim,m->usb.led_request,m->usb.led_ack,m->usb.led_release,m->usb.usbfs_closed};
            for(unsigned i=0;i<7;i++){
                int y=pf_list_row(s,i,0);
                pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
                const char *status=usb_label(values[i]);
                if(values[i]==PF_USB_PRESENT)status="PASS";
                else if(values[i]==PF_USB_ABSENT)status="FAIL";
                pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,status,2,PF_COLOR_MUTED);
            }
            const char *hint="LEFT LIVE  5 OF 5 / OBSERVE LED FLASHES";
            switch(m->usb.led_detail){
                case PF_LED_DETAIL_PREFLIGHT_ZERO: hint="LEFT LIVE  5 OF 5 / RX ZERO BYTES";break;
                case PF_LED_DETAIL_PREFLIGHT_DATA: hint="LEFT LIVE  5 OF 5 / RX EXISTING DATA";break;
                case PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK: hint="LEFT LIVE  5 OF 5 / RX OLD LED ACK";break;
                case PF_LED_DETAIL_PREFLIGHT_ERROR: hint="LEFT LIVE  5 OF 5 / RX ERROR";break;
                case PF_LED_DETAIL_SEND_ERROR: hint="LEFT LIVE  5 OF 5 / TX ERROR";break;
                case PF_LED_DETAIL_SEND_SHORT: hint="LEFT LIVE  5 OF 5 / TX SHORT";break;
                case PF_LED_DETAIL_PREPARED:
                    hint=(m->usb.led_release==PF_USB_PRESENT&&m->usb.usbfs_closed==PF_USB_PRESENT)?
                        "LEFT LIVE  5 OF 5 / RX QUIET - A TO BLINK":
                        "LEFT LIVE  5 OF 5 / CLEANUP UNKNOWN";
                    break;
                case PF_LED_DETAIL_PREP_LIMIT: hint="LEFT LIVE  5 OF 5 / RX PREP LIMIT";break;
                default:break;
            }
            pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,hint,1,PF_COLOR_MUTED);
            pf_footer(s,"BLINK",1,PF_COLOR_CONNECTED,"LOCAL LAB ONLY");
            return;
        }
        if(m->usb_detail_page==3){
            pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"USB LIVE DESCRIPTOR",3,PF_COLOR_CONNECTED);
            const char *names[]={"USB CHARACTER NODE","DEVICE OPEN","CACHED DESCRIPTOR","LIVE DESCRIPTOR","HANDLE CLOSED"};
            const pf_usb_state values[]={m->usb.usbfs_node_match,m->usb.usbfs_open,m->usb.usbfs_header_match,m->usb.usbfs_live_descriptor,m->usb.usbfs_closed};
            for(unsigned i=0;i<5;i++){
                int y=pf_list_row(s,i,0);
                pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
                const char *status=usb_label(values[i]);
                if(values[i]==PF_USB_PRESENT)status="PASS";
                else if(values[i]==PF_USB_ABSENT)status="FAIL";
                pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,status,2,PF_COLOR_MUTED);
            }
            pf_text_draw(s,PF_MARGIN,pf_list_row_y(6),"STANDARD DESCRIPTOR ONLY",2,PF_COLOR_MUTED);
            pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"LEFT NODE / RIGHT LED  4 OF 5",1,PF_COLOR_MUTED);
            pf_footer(s,"TEST",1,PF_COLOR_CONNECTED,"LOCAL USB ONLY");
            return;
        }
        if(m->usb_detail_page==2){
            pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"USB NODE READ TEST",3,PF_COLOR_CONNECTED);
            const char *names[]={"USB CHARACTER NODE","READ ONLY OPEN","DESCRIPTOR MATCH","HANDLE CLOSED"};
            const pf_usb_state values[]={m->usb.usbfs_node_match,m->usb.usbfs_open,m->usb.usbfs_header_match,m->usb.usbfs_closed};
            for(unsigned i=0;i<4;i++){
                int y=pf_list_row(s,i,0);
                pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
                const char *status=usb_label(values[i]);
                if(values[i]==PF_USB_PRESENT)status="PASS";
                else if(values[i]==PF_USB_ABSENT)status="FAIL";
                pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,status,2,PF_COLOR_MUTED);
            }
            pf_text_draw(s,PF_MARGIN,pf_list_row_y(5),"CACHED DESCRIPTOR ONLY",2,PF_COLOR_MUTED);
            pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"LEFT USBFS / RIGHT LIVE  3 OF 5",1,PF_COLOR_MUTED);
            pf_footer(s,"TEST",1,PF_COLOR_CONNECTED,"LOCAL READ ONLY");
            return;
        }
        if(m->usb_detail_page==1){
            pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"USBFS DIAGNOSTICS",3,PF_COLOR_CONNECTED);
            const char *names[]={"USBFS ROOT PATH","USB BUS/DEV ADDRESS","USB DEVICE PATH","READ ACCESS CHECK","WRITE ACCESS CHECK","DEVICE DESCRIPTOR"};
            const pf_usb_state values[]={m->usb.usbfs_root,m->usb.usbfs_address,m->usb.usbfs_path,m->usb.usbfs_read,m->usb.usbfs_write,m->usb.usbfs_descriptor};
            for(unsigned i=0;i<6;i++){
                int y=pf_list_row(s,i,0);
                pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
                const char *status=usb_label(values[i]);
                if(i==3||i==4){
                    if(values[i]==PF_USB_PRESENT)status="ALLOWED";
                    else if(values[i]==PF_USB_ABSENT)status="NOT ALLOWED";
                }
                pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,status,2,PF_COLOR_MUTED);
            }
            pf_text_draw(s,PF_MARGIN,pf_list_row_y(6)+8,"ACCESS CHECK ONLY / NO TRANSFERS",1,PF_COLOR_MUTED);
            pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"LEFT CDC / RIGHT TEST  2 OF 5",1,PF_COLOR_MUTED);
            pf_footer(s,"REFRESH",1,PF_COLOR_CONNECTED,"LOCAL DISCOVERY ONLY");
            return;
        }
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"USB DIAGNOSTICS",3,PF_COLOR_CONNECTED);
        const char *names[]={"USB INVENTORY","ESP USB CANDIDATE","CDC ACM INTERFACE","CDC ACM DRIVER","CDC SYS MODULE","CDC ACM BINDING","ACM NODE PATH"};
        const pf_usb_state values[]={m->usb.inventory,m->usb.candidate,m->usb.cdc_interface,m->usb.cdc_driver,m->usb.cdc_module,m->usb.cdc_binding,m->usb.acm_path};
        for(unsigned i=0;i<7;i++){
            int y=pf_list_row(s,i,0);
            pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,usb_label(values[i]),2,PF_COLOR_MUTED);
        }
        pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"RIGHT USBFS  1 OF 5 / SERIAL NOT TESTED",1,PF_COLOR_MUTED);
        pf_footer(s,"REFRESH",1,PF_COLOR_CONNECTED,"LOCAL DISCOVERY ONLY");
        return;
    }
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
    if(m->page==3){
        if(m->service_mode==2){pf_keyboard_draw(s,&m->service_keyboard);return;}
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,m->service_mode==1?"EDIT SERVICE":"REMOTE SERVICES",3,PF_COLOR_CONNECTED);
        if(m->service_mode==3){
            pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"DELETE SERVICE?",2,PF_COLOR_TEXT);
            pf_footer(s,"DELETE",1,PF_COLOR_CONNECTED,0);return;
        }
        if(m->service_mode==1){
            const char *values[]={m->service_edit.id,m->service_edit.name,m->service_edit.host,m->service_edit.ip,"",m->service_edit.path,m->service_edit.credential_ref,""};
            char port[12];snprintf(port,sizeof port,"%u",m->service_edit.port);values[4]=port;
            unsigned start=pf_list_page_start(m->service_field);
            for(unsigned slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<8;slot++){
                unsigned i=start+slot;int y=pf_list_row(s,slot,i==m->service_field);
                pf_text_draw(s,PF_MARGIN+12,y+5,service_labels[i],2,PF_COLOR_TEXT);
                pf_text_draw_fit(s,PF_MARGIN+12,y+23,values[i],1,PF_COLOR_MUTED,48);
            }
            pf_footer(s,"EDIT",1,PF_COLOR_CONNECTED,0);return;
        }
        if(!m->service_valid)pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"LOADING / UNAVAILABLE",2,PF_COLOR_MUTED);
        else{
            unsigned start=pf_list_page_start(m->service_focus);
            for(unsigned slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<=m->service_count;slot++){
                unsigned i=start+slot;if(i==8)break;int y=pf_list_row(s,slot,i==m->service_focus);
                pf_text_draw_fit(s,PF_MARGIN+12,y+12,i==m->service_count?"ADD SERVICE":m->service_names[i],2,PF_COLOR_TEXT,32);
            }
        }
        pf_footer(s,"SELECT",m->service_valid&&!m->service_request,PF_COLOR_CONNECTED,m->service_result==-2?"OUTCOME UNKNOWN":m->service_result==-1?"REQUEST REFUSED":m->service_health==1?"TAILNET OFFLINE":m->service_health==2?"CLOCK REQUIRED":m->service_health==3?"CA REQUIRED":m->service_health==4?"TCP FAILED":m->service_health==5?"TLS FAILED":m->service_health==6?"RESOURCE ERROR":m->service_health==7?"TLS VERIFIED":"RIGHT TEST / Y DELETE");return;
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
        if(m->usb_discovery_only&&i!=4)
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,i<2?"STATUS ONLY":"NOT AVAILABLE",2,PF_COLOR_MUTED);
    }
    pf_footer(s,"SELECT",!m->usb_discovery_only||m->focus==4||m->focus<2,PF_COLOR_CONNECTED,
              m->usb_discovery_only?(m->focus<2?"STATUS ONLY":m->focus!=4?"ADAPTER REQUIRED":0):0);
}
