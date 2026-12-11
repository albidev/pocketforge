#define _POSIX_C_SOURCE 200809L
#include "status_source.h"
#include "status_controller.h"
#include "usb_discovery.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Link the actual source adapter, worker, policy and controller. Only the
 * two local device functions are replaced; no real device access. */
static atomic_int entered,release_read,mode,summary_calls,detail_calls;
static void pause_ms(void){
    const struct timespec delay={0,1000000};nanosleep(&delay,0);
}
static void wait_entered(void){
    for(unsigned i=0;i<5000&&!atomic_load(&entered);i++)pause_ms();
    assert(atomic_load(&entered));
}
static void prepare(int m){
    atomic_store(&entered,0);atomic_store(&release_read,0);atomic_store(&mode,m);
}
static pf_usb_snapshot sample(void){
    atomic_store(&entered,1);
    for(unsigned i=0;i<5000&&!atomic_load(&release_read);i++)pause_ms();
    assert(atomic_load(&release_read));
    pf_usb_snapshot s={
        .inventory=PF_USB_PRESENT,.candidate=PF_USB_PRESENT,
        .usbfs_live_descriptor=PF_USB_PRESENT,.usbfs_closed=PF_USB_PRESENT,
        .net_result=PF_NET_VALID,.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP},
        .wifi_detail={.ip=0xc0000202u,.mask=0xffffff00u,.rssi=60,.auth=1}
    };
    switch(atomic_load(&mode)){
    case 1:s.usbfs_closed=PF_USB_UNKNOWN;break;
    case 2:s.net.ip=PF_CONN_DOWN;break;
    case 3:s.net_result=PF_NET_PREPARED;break;
    case 4:s.wifi_detail.auth=5;break;
    default:break;
    }
    return s;
}
static void paths(const char *a,const char *b,const char *c,const char *d){
    assert(!strcmp(a,"/sys/bus/usb/devices")&&!strcmp(b,"/dev"));
    assert(!strcmp(c,"/sys/bus/usb/drivers")&&!strcmp(d,"/sys/module"));
}
pf_usb_snapshot pf_usb_net_status(const char *a,const char *b,const char *c,const char *d){
    paths(a,b,c,d);atomic_fetch_add(&summary_calls,1);return sample();
}
pf_usb_snapshot pf_usb_wifi_detail(const char *a,const char *b,const char *c,const char *d){
    paths(a,b,c,d);atomic_fetch_add(&detail_calls,1);return sample();
}
static void tick(pf_status_controller *c,pf_status_worker *w,pf_poll_view view,
                 int gate,int manual,uint64_t now){
    pf_status_controller_step(c,w,view,gate,1,1,manual,now);
}
static void drain(pf_status_controller *c,pf_status_worker *w,pf_poll_view view,
                  int gate,uint64_t now){
    atomic_store(&release_read,1);
    for(unsigned i=0;i<5000&&c->policy.pending;i++){
        tick(c,w,view,gate,0,now);pause_ms();
    }
    assert(!c->policy.pending);
}
int main(void){
    pf_status_controller c;
    pf_status_worker w={0};
    pf_connected_menu menu={0};menu.usb_discovery_only=1;menu.page=9;
    atomic_init(&entered,0);atomic_init(&release_read,0);atomic_init(&mode,0);
    atomic_init(&summary_calls,0);atomic_init(&detail_calls,0);
    pf_status_controller_init(&c);
    assert(pf_status_worker_init(&w,pf_status_local_source,0));

    tick(&c,&w,PF_POLL_DETAILS,0,1,100);
    tick(&c,&w,PF_POLL_DETAILS,0,0,10000);
    assert(!c.policy.pending&&!atomic_load(&summary_calls)&&!atomic_load(&detail_calls));

    prepare(0);tick(&c,&w,PF_POLL_DETAILS,1,1,10001);
    wait_entered();assert(c.ui.phase==PF_STATUS_UI_REFRESHING);
    tick(&c,&w,PF_POLL_DETAILS,1,1,10002);
    assert(atomic_load(&detail_calls)==1&&!atomic_load(&summary_calls));
    drain(&c,&w,PF_POLL_DETAILS,1,10100);
    assert(c.ui.phase==PF_STATUS_UI_LIVE&&pf_status_controller_apply(&c,&menu));
    assert(menu.usb.wifi_detail.ip==0xc0000202u);

    /* A delayed detail response must not cross into a summary view. */
    prepare(0);tick(&c,&w,PF_POLL_DETAILS,1,1,10200);wait_entered();
    tick(&c,&w,PF_POLL_TAILNET,1,1,10201);
    assert(c.policy.pending&&atomic_load(&detail_calls)==2);
    drain(&c,&w,PF_POLL_TAILNET,1,10300);
    assert(c.snapshot.net_result!=PF_NET_VALID&&!c.snapshot.wifi_detail.ip);
    assert(!atomic_load(&summary_calls));

    prepare(0);tick(&c,&w,PF_POLL_TAILNET,1,1,10301);wait_entered();
    drain(&c,&w,PF_POLL_TAILNET,1,10400);
    menu.page=8;assert(c.ui.phase==PF_STATUS_UI_LIVE&&pf_status_controller_apply(&c,&menu));
    assert(menu.usb.net.tailnet==PF_CONN_UP&&!menu.usb.wifi_detail.ip);
    assert(atomic_load(&summary_calls)==1);

    /* Transport failures and inconsistent typed reports must both pause
     * scheduling and clear telemetry; only explicit A rearms same view. */
    uint64_t now=10500;
    for(int m=1;m<=4;m++){
        prepare(m);tick(&c,&w,PF_POLL_DETAILS,1,1,now);wait_entered();
        drain(&c,&w,PF_POLL_DETAILS,1,now+1);
        assert(c.ui.phase==PF_STATUS_UI_PAUSED&&c.snapshot.net_result!=PF_NET_VALID);
        assert(!c.snapshot.wifi_detail.ip);
        int calls=atomic_load(&detail_calls);
        tick(&c,&w,PF_POLL_DETAILS,1,0,now+20000);
        assert(!c.policy.pending&&atomic_load(&detail_calls)==calls);
        now+=20001;
    }
    prepare(0);tick(&c,&w,PF_POLL_DETAILS,1,1,now);wait_entered();
    tick(&c,&w,PF_POLL_DETAILS,0,0,now+1);
    drain(&c,&w,PF_POLL_DETAILS,0,now+2);
    assert(!c.active&&!c.policy.pending&&c.ui.phase==PF_STATUS_UI_MANUAL);
    pf_status_worker_destroy(&w);
    assert(!w.initialized&&atomic_load(&summary_calls)==1&&atomic_load(&detail_calls)==7);
    puts("PASS local source + worker + controller composition (stub USB only)");
    return 0;
}
