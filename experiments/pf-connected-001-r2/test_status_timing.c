#include "status_timing.h"
#include "pf_graphics.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t pixels[640*480];
static pf_surface s={pixels,640,480,640};
static pf_timing_stamp stamp(int64_t sec,int32_t usec){return (pf_timing_stamp){1,sec,usec};}
int main(void){
    pf_status_timing t=pf_status_timing_measure(stamp(100,999000),stamp(101,123000),PF_USB_PRESENT);
    assert(t.result==PF_TIMING_MEASURED&&t.ms==124&&t.closed==PF_USB_PRESENT);
    assert(pf_status_timing_measure(stamp(1,100),stamp(1,99),PF_USB_UNKNOWN).result==PF_TIMING_UNKNOWN);
    assert(pf_status_timing_measure(stamp(2,0),stamp(1,0),PF_USB_UNTESTED).result==PF_TIMING_UNKNOWN);
    assert(pf_status_timing_measure((pf_timing_stamp){0},stamp(1,0),PF_USB_UNTESTED).result==PF_TIMING_UNKNOWN);
    assert(pf_status_timing_measure(stamp(-1,0),stamp(1,0),PF_USB_UNTESTED).result==PF_TIMING_UNKNOWN);
    assert(pf_status_timing_measure(stamp(1,1000000),stamp(2,0),PF_USB_UNTESTED).result==PF_TIMING_UNKNOWN);
    assert(pf_status_timing_measure(stamp(1,0),stamp(61,0),PF_USB_PRESENT).ms==60000);
    assert(pf_status_timing_measure(stamp(1,0),stamp(61,1),PF_USB_PRESENT).result==PF_TIMING_OVER_LIMIT);
    assert(pf_status_timing_measure(stamp(0,0),stamp(INT64_MAX,0),PF_USB_PRESENT).result==PF_TIMING_OVER_LIMIT);
    pf_clear(&s,0);
    pf_status_timing none={0};
    uint32_t empty=pf_surface_hash(&s);
    pf_status_timing_draw(&s,&none);assert(pf_surface_hash(&s)==empty);
    pf_status_timing_draw(&s,&t);uint32_t drawn=pf_surface_hash(&s);assert(drawn!=empty);
    unsigned changed=0;
    for(unsigned y=0;y<480;y++)for(unsigned x=0;x<640;x++)if(pixels[y*640+x]){
        assert(y>=88&&y<95&&x>=330&&x<604);changed++;
    }
    assert(changed);
    pf_clear(&s,0);t.closed=PF_USB_UNKNOWN;pf_status_timing_draw(&s,&t);
    assert(pf_surface_hash(&s)!=drawn);
    puts("PASS manual timing arithmetic and bounded status header overlay");
    return 0;
}
