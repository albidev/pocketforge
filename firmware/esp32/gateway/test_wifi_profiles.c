#include "wifi_profiles.h"
#include <assert.h>
#include <string.h>
int main(void){
    pf_wifi_profiles p;pf_wifi_profiles_init(&p);
    assert(p.active==-1&&!p.count);
    assert(pf_wifi_profiles_put(&p,"Home","short")==-1);
    assert(pf_wifi_profiles_put(&p,"Home","Example123")==0);
    assert(pf_wifi_profiles_put(&p,"Office","Example456")==1);
    assert(pf_wifi_profiles_put(&p,"Home","Updated123")==0&&p.count==2);
    assert(!strcmp(p.entries[0].password,"Updated123"));
    assert(!pf_wifi_profiles_select(&p,1));
    assert(pf_wifi_profiles_remove(&p,1)==-1);
    assert(!pf_wifi_profiles_remove(&p,0)&&p.active==0&&p.count==1);
    assert(!strcmp(p.entries[0].ssid,"Office"));
    for(unsigned i=0;i<sizeof p.entries[1].password;i++)assert(!p.entries[1].password[i]);
    for(unsigned i=1;i<PF_WIFI_PROFILE_MAX;i++){char ssid[]={ 'A',(char)('0'+i),0 };assert(pf_wifi_profiles_put(&p,ssid,"Example123")== (int)i);}
    assert(pf_wifi_profiles_put(&p,"Overflow","Example123")==-1);
    pf_wifi_profiles_init(&p);assert(!p.count&&p.active==-1);
    return 0;
}
