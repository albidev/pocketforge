#ifndef PF_SERVICE_CLIENT_H
#define PF_SERVICE_CLIENT_H
#include "native_client.h"
#include "service_profiles.h"
int pf_service_client_list(pf_client *c,unsigned *count);
int pf_service_client_get(pf_client *c,unsigned index,pf_service_profile *out);
/* 0 acknowledged, -1 refused, -2 uncertain. Never retries. */
int pf_service_client_save(pf_client *c,const pf_service_profile *p);
int pf_service_client_delete(pf_client *c,const char *id);
typedef enum {PF_HEALTH_UNKNOWN,PF_HEALTH_OFFLINE,PF_HEALTH_CLOCK_REQUIRED,PF_HEALTH_TRUST_REQUIRED,PF_HEALTH_TCP_FAILED,PF_HEALTH_TLS_FAILED,PF_HEALTH_RESOURCE_ERROR,PF_HEALTH_TLS_VERIFIED} pf_health_result;
/* TLS reachability only; never application health. */
int pf_service_client_health(pf_client *,const char *,pf_health_result *);
#endif
