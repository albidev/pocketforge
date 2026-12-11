#ifndef PF_WIFI_DETAIL_WIRE_H
#define PF_WIFI_DETAIL_WIRE_H
#include <stdint.h>
#include <stdio.h>
/* Fixed local status report, not a configurable command or network API.
 * IPv4 values are in host numeric order. Zero means not reported. */
#define PF_WIFI_DETAIL_WIRE_LEN 54u
static inline int pf_wifi_detail_encode(char *out,size_t cap,
    unsigned a,unsigned i,unsigned t,unsigned rssi,unsigned auth,
    uint32_t ip,uint32_t gw,uint32_t mask,uint32_t dns){
    if(!out||cap<=PF_WIFI_DETAIL_WIRE_LEN||a>1||i>a||t>i||
       (rssi>127&&rssi!=255)||(auth>4&&auth!=255)||
       (!a&&(rssi!=255||auth!=255))||
       (!i&&(ip||gw||mask||dns))||(i&&!ip))return 0;
    int n=snprintf(out,cap,"WFD1 %u %u %u %03u %02x %08lx %08lx %08lx %08lx\n",
        a,i,t,rssi,auth,(unsigned long)ip,(unsigned long)gw,
        (unsigned long)mask,(unsigned long)dns);
    return n==(int)PF_WIFI_DETAIL_WIRE_LEN;
}
#endif
