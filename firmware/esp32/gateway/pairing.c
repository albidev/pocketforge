#include "pairing.h"
#include <string.h>
static void wipe(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
int pf_pairing_url(pf_client *c,char url[PF_PAIRING_URL_CAP]){
    if(!url)return -1;
    wipe(url,PF_PAIRING_URL_CAP);
    if(!c||!c->ready||c->opened||!c->exchange)return -1;
    char r[PF_PAIRING_URL_CAP+6]={0};
    int n=c->exchange(c->ctx,"AUTH\n",r,sizeof r),rc=-1;
    if(n<0||(size_t)n>=sizeof r){c->ready=0;rc=-2;}
    else if(n>13&&n-5<PF_PAIRING_URL_CAP&&!memcmp(r,"AUTH https://",13)){
        /* Default public Tailscale control plane only; reject other hosts. */
        const char prefix[]="AUTH https://login.tailscale.com/";
        if((size_t)n>sizeof prefix-1&&!memcmp(r,prefix,sizeof prefix-1)){
            int valid=1;
            for(int i=5;i<n;i++)if((unsigned char)r[i]<=32||(unsigned char)r[i]>=127||r[i]=='\\')valid=0;
            if(valid){memcpy(url,r+5,(size_t)n-5);rc=0;}
        }
    }
    wipe(r,sizeof r);return rc;
}
