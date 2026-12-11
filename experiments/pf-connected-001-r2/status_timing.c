#include "status_timing.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <stdio.h>

static int stamp_valid(pf_timing_stamp s){
    return s.valid&&s.sec>=0&&s.usec>=0&&s.usec<1000000;
}
pf_status_timing pf_status_timing_measure(pf_timing_stamp start,pf_timing_stamp end,pf_usb_state closed){
    pf_status_timing r={.result=PF_TIMING_UNKNOWN,.closed=closed};
    if(!stamp_valid(start)||!stamp_valid(end)||end.sec<start.sec)return r;
    uint64_t seconds=(uint64_t)end.sec-(uint64_t)start.sec;
    if(seconds>61u){r.result=PF_TIMING_OVER_LIMIT;return r;}
    int64_t micros=(int64_t)seconds*1000000+end.usec-start.usec;
    if(micros<0)return r;
    if(micros>60000000){r.result=PF_TIMING_OVER_LIMIT;return r;}
    r.result=PF_TIMING_MEASURED;r.ms=(unsigned)(micros/1000);
    return r;
}
void pf_status_timing_draw(pf_surface *s,const pf_status_timing *t){
    if(!s||!t||t->result==PF_TIMING_NONE)return;
    const char *closed=t->closed==PF_USB_PRESENT?"CLOSE OK":
                       t->closed==PF_USB_UNTESTED?"CLOSE N/A":"CLOSE UNKNOWN";
    char label[48];
    if(t->result==PF_TIMING_MEASURED)
        snprintf(label,sizeof label,"READ %u MS / %s",t->ms,closed);
    else if(t->result==PF_TIMING_OVER_LIMIT)
        snprintf(label,sizeof label,"READ OVER 60S / %s",closed);
    else snprintf(label,sizeof label,"TIME UNKNOWN / %s",closed);
    pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,PF_LIST_TITLE_Y+6,label,1,PF_COLOR_MUTED);
}
