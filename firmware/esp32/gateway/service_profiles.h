#ifndef PF_SERVICE_PROFILES_H
#define PF_SERVICE_PROFILES_H
#include <stdint.h>
#define PF_SERVICE_MAX 8
typedef struct {
    char id[24], name[40], host[128], ip[16], path[128], credential_ref[48];
    uint16_t port;
} pf_service_profile;
typedef struct { pf_service_profile entries[PF_SERVICE_MAX]; unsigned count; } pf_service_profiles;
int pf_service_validate(const pf_service_profile *p);
int pf_service_put(pf_service_profiles *p,const pf_service_profile *entry);
int pf_service_remove(pf_service_profiles *p,const char *id);
#endif
