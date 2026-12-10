#include "usb_discovery.h"
#include <assert.h>
#include <stdio.h>
static void check(const char *root,const char *name,pf_usb_state inv,pf_usb_state candidate,
                  pf_usb_state binding,pf_usb_state node){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    pf_usb_snapshot r=pf_usb_discover(usb,dev);
    printf("fixture %s: actual=%d/%d/%d/%d expected=%d/%d/%d/%d\n",
           name,(int)r.inventory,(int)r.candidate,(int)r.cdc_binding,(int)r.acm_path,
           (int)inv,(int)candidate,(int)binding,(int)node);
    fflush(stdout);
    assert(r.inventory==inv&&r.candidate==candidate&&r.cdc_binding==binding&&r.acm_path==node);
}
int main(int argc,char **argv){
    assert(argc==2);
    check(argv[1],"missing",PF_USB_UNAVAILABLE,PF_USB_UNKNOWN,PF_USB_UNKNOWN,PF_USB_UNAVAILABLE);
    check(argv[1],"empty",PF_USB_PRESENT,PF_USB_ABSENT,PF_USB_UNKNOWN,PF_USB_ABSENT);
    check(argv[1],"unrelated",PF_USB_PRESENT,PF_USB_ABSENT,PF_USB_UNKNOWN,PF_USB_ABSENT);
    check(argv[1],"partial",PF_USB_UNKNOWN,PF_USB_UNKNOWN,PF_USB_UNKNOWN,PF_USB_ABSENT);
    check(argv[1],"match",PF_USB_PRESENT,PF_USB_PRESENT,PF_USB_PRESENT,PF_USB_PRESENT);
    check(argv[1],"node-only",PF_USB_PRESENT,PF_USB_ABSENT,PF_USB_UNKNOWN,PF_USB_PRESENT);
    check(argv[1],"other-driver",PF_USB_PRESENT,PF_USB_PRESENT,PF_USB_ABSENT,PF_USB_ABSENT);
    puts("PASS seven synthetic USB inventory cases");return 0;
}
