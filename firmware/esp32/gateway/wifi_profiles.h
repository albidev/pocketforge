#ifndef PF_WIFI_PROFILES_H
#define PF_WIFI_PROFILES_H
#define PF_WIFI_PROFILE_MAX 8
typedef struct { char ssid[33], password[64]; } pf_wifi_profile;
typedef struct { pf_wifi_profile entries[PF_WIFI_PROFILE_MAX]; unsigned count; int active; } pf_wifi_profiles;
void pf_wifi_profiles_init(pf_wifi_profiles *p);
int pf_wifi_profiles_put(pf_wifi_profiles *p,const char *ssid,const char *password);
int pf_wifi_profiles_select(pf_wifi_profiles *p,unsigned index);
int pf_wifi_profiles_remove(pf_wifi_profiles *p,unsigned index);
#endif
