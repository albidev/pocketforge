#ifndef PF_NATIVE_CLIENT_H
#define PF_NATIVE_CLIENT_H
#include <stddef.h>
/* Exchange must enforce timeout, return response length excluding LF, or -1.
 * On failure caller must reset transport before reuse. */
typedef int (*pf_exchange)(void *, const char *, char *, size_t);
typedef struct { pf_exchange exchange; void *ctx; int ready; int opened; } pf_client;
int pf_client_hello(pf_client *c);
int pf_client_status(pf_client *c);
int pf_client_probe(pf_client *c);
int pf_client_open(pf_client *c);
int pf_client_send(pf_client *c, const unsigned char *data, size_t n);
int pf_client_recv(pf_client *c, unsigned char *data, size_t cap);
int pf_client_close(pf_client *c);
#endif
