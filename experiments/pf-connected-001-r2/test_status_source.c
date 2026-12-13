#include "status_source.h"
#include "usb_discovery.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned summary_calls,detail_calls;
static pf_usb_snapshot fixture;

static void paths(const char *a,const char *b,const char *c,const char *d){
    assert(!strcmp(a,"/sys/bus/usb/devices")&&!strcmp(b,"/dev"));
    assert(!strcmp(c,"/sys/bus/usb/drivers")&&!strcmp(d,"/sys/module"));
}
pf_usb_snapshot pf_usb_net_status(const char *a,const char *b,const char *c,const char *d){
    paths(a,b,c,d);++summary_calls;return fixture;
}
pf_usb_snapshot pf_usb_wifi_detail(const char *a,const char *b,const char *c,const char *d){
    paths(a,b,c,d);++detail_calls;return fixture;
}
static void valid_fixture(void){
    fixture=(pf_usb_snapshot){
        .inventory=PF_USB_PRESENT,.candidate=PF_USB_PRESENT,
        .usbfs_live_descriptor=PF_USB_PRESENT,.usbfs_closed=PF_USB_PRESENT,
        .net_result=PF_NET_VALID,.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_DOWN},
        .wifi_detail={.ip=1,.gateway=2,.mask=3,.dns=4,.rssi=60,.auth=3}
    };
}
static void empty(const pf_status_sample *s){
    assert(s->net.associated==PF_CONN_UNKNOWN&&s->net.ip==PF_CONN_UNKNOWN&&
           s->net.tailnet==PF_CONN_UNKNOWN);
    assert(!s->wifi.ip&&!s->wifi.gateway&&!s->wifi.mask&&!s->wifi.dns&&
           !s->wifi.rssi&&!s->wifi.auth);
}
static void rejected(void){
    pf_status_sample s={.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP},.wifi={.ip=1}};
    int result=pf_status_local_source(0,PF_POLL_DETAILS,&s);
#ifdef PF_R2_WALK_TEST
    assert(result<=0);
#else
    assert(!result);
#endif
    empty(&s);
}
int main(void){
    pf_status_sample s;
    valid_fixture();
    assert(!pf_status_local_source(0,PF_POLL_NONE,&s));empty(&s);
    assert(!pf_status_local_source(0,PF_POLL_WIFI,0));
    assert(!summary_calls&&!detail_calls);
    assert(pf_status_local_source(0,PF_POLL_WIFI,&s));
    assert(summary_calls==1&&!detail_calls&&s.net.associated==PF_CONN_UP&&
           s.net.ip==PF_CONN_UP&&s.net.tailnet==PF_CONN_DOWN&&!s.wifi.ip&&!s.wifi.auth);
    assert(pf_status_local_source(0,PF_POLL_TAILNET,&s));
    assert(summary_calls==2&&!detail_calls&&!s.wifi.ip&&!s.wifi.rssi);
    assert(pf_status_local_source(0,PF_POLL_DETAILS,&s));
    assert(summary_calls==2&&detail_calls==1&&s.wifi.ip==1&&s.wifi.auth==3);
    for(int r=PF_NET_NOT_TESTED;r<=PF_NET_UNSUPPORTED;r++){
        if(r==PF_NET_VALID)continue;
        valid_fixture();fixture.net_result=(pf_net_result)r;
#ifdef PF_R2_WALK_TEST
        if(r==PF_NET_PREPARED){
            assert(pf_status_local_source(0,PF_POLL_DETAILS,&s)==PF_STATUS_SOURCE_PREPARED);
            empty(&s);continue;
        }
#endif
        rejected();
    }
    valid_fixture();fixture.usbfs_closed=PF_USB_UNKNOWN;rejected();
    valid_fixture();fixture.usbfs_closed=PF_USB_UNTESTED;rejected();
    valid_fixture();fixture.candidate=PF_USB_ABSENT;rejected();
    valid_fixture();fixture.inventory=PF_USB_UNKNOWN;rejected();
    valid_fixture();fixture.usbfs_live_descriptor=PF_USB_UNKNOWN;rejected();
    assert(summary_calls==2&&detail_calls==14);
#ifdef PF_R2_WALK_TEST
    valid_fixture();fixture.net_result=PF_NET_PREPARED;fixture.usbfs_closed=PF_USB_UNKNOWN;rejected();
    valid_fixture();fixture.net_result=PF_NET_PREPARED;fixture.inventory=PF_USB_UNKNOWN;rejected();
    valid_fixture();fixture.net_result=PF_NET_PREPARED;fixture.usbfs_live_descriptor=PF_USB_UNKNOWN;rejected();
    valid_fixture();fixture.net_result=PF_NET_PREPARED;fixture.candidate=PF_USB_ABSENT;rejected();
    assert(detail_calls==18);
    valid_fixture();fixture.net_result=PF_NET_IO_ERROR;
    assert(pf_status_local_source(0,PF_POLL_DETAILS,&s)==-PF_NET_IO_ERROR);empty(&s);
    valid_fixture();fixture.net_result=PF_NET_CLEANUP_UNKNOWN;
    assert(pf_status_local_source(0,PF_POLL_DETAILS,&s)==-PF_NET_CLEANUP_UNKNOWN);empty(&s);
    valid_fixture();fixture.net_result=PF_NET_INVALID_REPLY;
    assert(pf_status_local_source(0,PF_POLL_DETAILS,&s)==-PF_NET_INVALID_REPLY);empty(&s);
#endif
    puts("PASS isolated local status source routing and failure projection");
    return 0;
}
