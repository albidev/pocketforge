#include "status_inputs.h"
#include "monotonic_clock.h"

#define META_MS UINT64_C(1000)
pf_presence pf_status_presence(const pf_usb_snapshot *s){
    if(!s||s->inventory!=PF_USB_PRESENT)return PF_PRESENCE_UNKNOWN;
    if(s->candidate==PF_USB_ABSENT)return PF_PRESENCE_ABSENT;
    if(s->candidate==PF_USB_PRESENT&&s->usbfs_descriptor==PF_USB_PRESENT&&
       s->usbfs_address==PF_USB_PRESENT&&s->usbfs_path==PF_USB_PRESENT)
        return PF_PRESENCE_CANDIDATE;
    return PF_PRESENCE_UNKNOWN;
}
pf_status_lifecycle pf_status_inputs_observe(pf_status_inputs *s,int in_view,int request,int active,
                                            pf_status_metadata_source source,void *context){
    pf_status_lifecycle sig={.board_present=PF_PRESENCE_UNKNOWN};
    if(!s)return sig;
    uint64_t now;
    if(!in_view||!pf_monotonic_ms(&now)||(s->valid&&now<s->last_ms)){
        *s=(pf_status_inputs){0};return sig;
    }
    if(!s->valid||now-s->at_ms>=META_MS){
        s->valid=0;
        if((request||active)&&source){
            pf_usb_snapshot snap=source(context);
            uint64_t end;
            if(!pf_monotonic_ms(&end)||end<now||end-now>=META_MS){
                *s=(pf_status_inputs){0};return sig;
            }
            s->presence=pf_status_presence(&snap);
            /* Timestamp the beginning, not the end of the scan. */
            s->at_ms=now;s->valid=1;now=end;
        }
    }
    s->last_ms=now;
    sig.now_ms=now;
    if(s->valid)sig.board_present=s->presence;
    /* Neither metadata nor clock establishes awake/foreground semantics. */
    return sig;
}
pf_usb_snapshot pf_status_metadata_stock(void *unused){
    (void)unused;
    return pf_usb_discover("/sys/bus/usb/devices","/dev","/sys/bus/usb/drivers","/sys/module");
}
