#ifndef PF_PROFILE_CLIENT_H
#define PF_PROFILE_CLIENT_H
#include "native_client.h"
int pf_profile_list(pf_client *c,unsigned *count,int *active);
int pf_profile_get(pf_client *c,unsigned index,char ssid[33]);
/* 0 acknowledged, -1 refused, -2 unknown. */
int pf_profile_select(pf_client *c,unsigned index);
int pf_profile_delete(pf_client *c,unsigned index);
#endif
