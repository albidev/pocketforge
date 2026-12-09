#ifndef PF_PAIRING_H
#define PF_PAIRING_H
#include "native_client.h"
#define PF_PAIRING_URL_CAP 256
/* 0 URL received, -1 unavailable or invalid, -2 transport failure. */
int pf_pairing_url(pf_client *c,char url[PF_PAIRING_URL_CAP]);
#endif
