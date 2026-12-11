#include "pf_connected.h"
#include "pf_theme.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t first[640*480],second[640*480];
static pf_surface a={first,640,480,640},b={second,640,480,640};

static pf_connected_menu sample(unsigned page){
    pf_connected_menu m={0};
    m.usb_discovery_only=1;m.page=page;
    m.usb.net_result=PF_NET_VALID;
    m.usb.net=(pf_net_report){PF_CONN_UP,PF_CONN_UP,PF_CONN_UP};
    m.usb.candidate=PF_USB_PRESENT;
    m.usb.wifi_detail=(pf_wifi_detail){0xc0000202u,0xc0000201u,0xffffff00u,0xc0000201u,60,1};
    return m;
}
int main(void){
    for(unsigned page=7;page<=9;page++){
        pf_connected_menu m=sample(page),empty=m;
        empty.usb=(pf_usb_snapshot){0};
        m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,2};
        pf_connected_menu_draw(&a,&m,0);
        empty.status_ui=m.status_ui;
        pf_connected_menu_draw(&b,&empty,0);
        assert(memcmp(first,second,sizeof first));
        m.status_ui.sample_age_s=3;
        pf_connected_menu_draw(&b,&m,0);
        assert(memcmp(first,second,sizeof first));
        m.status_ui.sample_age_s=15;
        empty.status_ui=(pf_status_ui){PF_STATUS_UI_STALE,0};
        pf_connected_menu_draw(&a,&m,0);
        pf_connected_menu_draw(&b,&empty,0);
        assert(!memcmp(first,second,sizeof first));
        const pf_status_ui_phase hidden[]={PF_STATUS_UI_WAITING,PF_STATUS_UI_REFRESHING,PF_STATUS_UI_STALE,PF_STATUS_UI_PAUSED};
        for(unsigned i=0;i<sizeof hidden/sizeof hidden[0];i++){
            m.status_ui=empty.status_ui=(pf_status_ui){hidden[i],0};
            pf_connected_menu_draw(&a,&m,0);
            pf_connected_menu_draw(&b,&empty,0);
            assert(!memcmp(first,second,sizeof first));
        }
        m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,0};
        pf_connected_menu_input(&m,PF_ACCEPT);
        assert(m.usb_refresh_requested&&m.status_ui.phase==PF_STATUS_UI_MANUAL);
        m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,1};
        pf_connected_menu_input(&m,PF_BACK);
        assert(m.status_ui.phase==PF_STATUS_UI_MANUAL&&!m.usb_refresh_requested);
    }
    pf_connected_menu m=sample(7);
    m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,2};
    pf_connected_menu_input(&m,PF_RIGHT);
    assert(m.page==9&&m.status_ui.phase==PF_STATUS_UI_MANUAL);
    m.status_ui=(pf_status_ui){PF_STATUS_UI_LIVE,2};
    pf_connected_menu_input(&m,PF_LEFT);
    assert(m.page==7&&m.status_ui.phase==PF_STATUS_UI_MANUAL);
    puts("PASS status freshness UI: three pages, age change, expiry, masked stale values, navigation reset");
    return 0;
}
