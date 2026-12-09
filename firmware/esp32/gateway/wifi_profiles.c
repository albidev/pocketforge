#include "wifi_profiles.h"
#include <string.h>
static void wipe(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
static int valid(const char *s,unsigned min,unsigned max){
    if(!s)return 0;
    unsigned n=0;
    while(n<=max&&s[n]){if((unsigned char)s[n]<32||(unsigned char)s[n]>126)return 0;n++;}
    return n>=min&&n<=max;
}
void pf_wifi_profiles_init(pf_wifi_profiles *p){if(p){wipe(p,sizeof *p);p->active=-1;}}
int pf_wifi_profiles_put(pf_wifi_profiles *p,const char *ssid,const char *password){
    if(!p||p->count>PF_WIFI_PROFILE_MAX||!valid(ssid,1,32)||!valid(password,8,63))return -1;
    unsigned i=0;
    while(i<p->count&&strcmp(p->entries[i].ssid,ssid))i++;
    if(i==PF_WIFI_PROFILE_MAX)return -1;
    pf_wifi_profile next={0};
    memcpy(next.ssid,ssid,strlen(ssid));memcpy(next.password,password,strlen(password));
    wipe(&p->entries[i],sizeof next);p->entries[i]=next;wipe(&next,sizeof next);
    if(i==p->count)p->count++;
    return (int)i;
}
int pf_wifi_profiles_select(pf_wifi_profiles *p,unsigned index){
    if(!p||p->count>PF_WIFI_PROFILE_MAX||index>=p->count)return -1;
    p->active=(int)index;return 0;
}
int pf_wifi_profiles_remove(pf_wifi_profiles *p,unsigned index){
    if(!p||p->count>PF_WIFI_PROFILE_MAX||index>=p->count||p->active==(int)index)return -1;
    memmove(&p->entries[index],&p->entries[index+1],(p->count-index-1)*sizeof p->entries[0]);
    wipe(&p->entries[--p->count],sizeof p->entries[0]);
    if(p->active>(int)index)p->active--;
    return 0;
}
