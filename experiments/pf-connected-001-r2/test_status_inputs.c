#include "status_inputs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int calls;
static pf_usb_snapshot sample;
static pf_usb_snapshot metadata(void *unused){(void)unused;++calls;return sample;}
static pf_usb_snapshot fixture(const char *root,const char *name){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&(size_t)a<sizeof usb&&b>0&&(size_t)b<sizeof dev);
    return pf_usb_discover(usb,dev,0,0);
}
int main(int argc,char **argv){
    assert(argc==2);
    const char *names[]={"empty","match","unrelated","partial","usbfs-ambiguous","usbfs-partial","usbfs-missing-node","usbfs-bad-descriptor","usbfs-invalid-address"};
    const pf_presence expected[]={PF_PRESENCE_ABSENT,PF_PRESENCE_CANDIDATE,PF_PRESENCE_ABSENT,PF_PRESENCE_UNKNOWN,PF_PRESENCE_UNKNOWN,PF_PRESENCE_UNKNOWN,PF_PRESENCE_UNKNOWN,PF_PRESENCE_UNKNOWN,PF_PRESENCE_UNKNOWN};
    for(unsigned i=0;i<sizeof names/sizeof names[0];i++){
        pf_usb_snapshot snap=fixture(argv[1],names[i]);
        assert(pf_status_presence(&snap)==expected[i]);
        assert(snap.usbfs_open==PF_USB_UNTESTED&&snap.usbfs_live_descriptor==PF_USB_UNTESTED);
    }
    pf_status_inputs state={0};
    sample=fixture(argv[1],"match");
    pf_status_lifecycle sig=pf_status_inputs_observe(&state,0,1,1,metadata,0);
    assert(!calls&&!sig.verified&&sig.board_present==PF_PRESENCE_UNKNOWN);
    sig=pf_status_inputs_observe(&state,1,0,0,metadata,0);
    assert(!calls&&!sig.verified&&sig.board_present==PF_PRESENCE_UNKNOWN);
    sig=pf_status_inputs_observe(&state,1,1,0,metadata,0);
    assert(calls==1&&!sig.verified&&!sig.awake&&sig.board_present==PF_PRESENCE_CANDIDATE);
    sig=pf_status_inputs_observe(&state,1,0,0,metadata,0);
    assert(calls==1&&!sig.verified&&sig.board_present==PF_PRESENCE_CANDIDATE);
    sig=pf_status_inputs_observe(&state,0,0,0,metadata,0);
    assert(calls==1&&!state.valid&&sig.board_present==PF_PRESENCE_UNKNOWN);
    sample=fixture(argv[1],"empty");
    sig=pf_status_inputs_observe(&state,1,1,0,metadata,0);
    assert(calls==2&&!sig.verified&&sig.board_present==PF_PRESENCE_ABSENT);
    puts("PASS independent metadata: absent, candidate, ambiguous, malformed, explicit/cache, locked lifecycle");
    return 0;
}
