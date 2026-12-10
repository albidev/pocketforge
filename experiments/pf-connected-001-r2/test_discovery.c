#include "usb_discovery.h"
#include <assert.h>
#include <stdio.h>
static void check(const char *root,const char *name,pf_usb_state inv,pf_usb_state candidate,
                  pf_usb_state binding,pf_usb_state node,pf_usb_state cls,
                  pf_usb_state driver,pf_usb_state module){
    char usb[512],dev[512],drivers[512],modules[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    int c=snprintf(drivers,sizeof drivers,"%s/%s/drivers",root,name);
    int d=snprintf(modules,sizeof modules,"%s/%s/modules",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    assert(c>0&&c<(int)sizeof drivers&&d>0&&d<(int)sizeof modules);
    pf_usb_snapshot r=pf_usb_discover(usb,dev,drivers,modules);
    printf("fixture %s: actual=%d/%d/%d/%d/%d/%d/%d expected=%d/%d/%d/%d/%d/%d/%d\n",
           name,(int)r.inventory,(int)r.candidate,(int)r.cdc_binding,(int)r.acm_path,
           (int)r.cdc_interface,(int)r.cdc_driver,(int)r.cdc_module,
           (int)inv,(int)candidate,(int)binding,(int)node,(int)cls,(int)driver,(int)module);
    fflush(stdout);
    assert(r.inventory==inv&&r.candidate==candidate&&r.cdc_binding==binding&&r.acm_path==node);
    assert(r.cdc_interface==cls&&r.cdc_driver==driver&&r.cdc_module==module);
}
#define P PF_USB_PRESENT
#define A PF_USB_ABSENT
#define U PF_USB_UNKNOWN
#define X PF_USB_UNAVAILABLE
int main(int argc,char **argv){
    assert(argc==2);
    check(argv[1],"missing",X,U,U,X,U,X,X);
    check(argv[1],"empty",P,A,U,A,U,A,A);
    check(argv[1],"unrelated",P,A,U,A,U,A,A);
    check(argv[1],"partial",U,U,U,A,U,A,A);
    check(argv[1],"match",P,P,P,P,P,P,P);
    check(argv[1],"node-only",P,A,U,P,U,A,A);
    check(argv[1],"other-driver",P,P,A,A,A,A,A);
    check(argv[1],"unbound",P,P,U,A,P,P,A);
    check(argv[1],"malformed-class",P,P,U,A,U,A,A);
    check(argv[1],"driver-only",P,A,U,A,U,P,A);
    check(argv[1],"module-only",P,A,U,A,U,A,P);
    puts("PASS eleven synthetic USB driver inventory cases");return 0;
}
