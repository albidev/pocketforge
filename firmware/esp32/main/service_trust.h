#ifndef PF_SERVICE_TRUST_H
#define PF_SERVICE_TRUST_H
#include <stddef.h>
#include <stdint.h>
#include <time.h>
/* Trust material is installed out of band by the owner, never learned from peer. */
int pf_service_trust_load(unsigned char *,size_t,size_t *);
int pf_service_clock_accept(time_t,int);
int pf_service_clock_ready(void);
#endif
