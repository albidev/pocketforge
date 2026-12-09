#ifndef PF_SERVICE_STATUS_H
#define PF_SERVICE_STATUS_H
#include "native_client.h"
typedef enum { PF_UNKNOWN, PF_UNAVAILABLE, PF_AVAILABLE } pf_availability;
typedef struct { pf_availability gateway, tailnet, endpoint, service; } pf_service_status;
/* Only transport diagnostics; service remains unknown until authenticated adapter exists. */
pf_service_status pf_service_check(pf_client *client);
#endif
