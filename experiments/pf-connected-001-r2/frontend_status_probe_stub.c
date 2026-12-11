#define _POSIX_C_SOURCE 200809L
#include "usb_discovery.h"
#include <assert.h>
#include <time.h>
#include <string.h>

/* Test-only substitute; never linked to the local stock candidate. */
pf_usb_snapshot pf_usb_net_status(const char *a,const char *b,const char *c,const char *d){
    assert(!strcmp(a,"/sys/bus/usb/devices")&&!strcmp(b,"/dev"));
    assert(!strcmp(c,"/sys/bus/usb/drivers")&&!strcmp(d,"/sys/module"));
    const struct timespec delay={0,20000000};
    nanosleep(&delay,0);
    return (pf_usb_snapshot){
        .inventory=PF_USB_PRESENT,.candidate=PF_USB_PRESENT,
        .usbfs_live_descriptor=PF_USB_PRESENT,.usbfs_closed=PF_USB_PRESENT,
        .net_result=PF_NET_VALID,.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_DOWN}
    };
}
pf_usb_snapshot pf_usb_wifi_detail(const char *a,const char *b,const char *c,const char *d){
    (void)a;(void)b;(void)c;(void)d;
    assert(!"unexpected detail request");return (pf_usb_snapshot){0};
}
