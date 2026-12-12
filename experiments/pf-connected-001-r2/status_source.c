#include "status_source.h"
#include "usb_discovery.h"

int pf_status_local_source(void *context,pf_poll_view view,pf_status_sample *out){
    (void)context;
    if(!out)return 0;
    *out=(pf_status_sample){0};
    if(view!=PF_POLL_WIFI&&view!=PF_POLL_TAILNET&&view!=PF_POLL_DETAILS)return 0;
    pf_usb_snapshot (*read_status)(const char *,const char *,const char *,const char *)=
        view==PF_POLL_DETAILS?pf_usb_wifi_detail:pf_usb_net_status;
    pf_usb_snapshot s=read_status("/sys/bus/usb/devices","/dev",
                                 "/sys/bus/usb/drivers","/sys/module");
    /* PF_NET_VALID includes the existing release check. Also require the
     * reported close and verified descriptor; never project residual data. */
    if(s.usbfs_closed!=PF_USB_PRESENT||
       s.inventory!=PF_USB_PRESENT||s.candidate!=PF_USB_PRESENT||
       s.usbfs_live_descriptor!=PF_USB_PRESENT)return 0;
#ifdef PF_R2_WALK_TEST
    /* PREPARED means the read drained residual bytes, issued no new
     * command, and released/closed successfully. Never retry uncertainty. */
    if(s.net_result==PF_NET_PREPARED)return PF_STATUS_SOURCE_PREPARED;
#endif
    if(s.net_result!=PF_NET_VALID)return 0;
    out->net=s.net;
    if(view==PF_POLL_DETAILS)out->wifi=s.wifi_detail;
    /* The worker additionally validates typed state consistency. */
    return 1;
}
