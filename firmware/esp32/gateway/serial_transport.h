#ifndef PF_SERIAL_TRANSPORT_H
#define PF_SERIAL_TRANSPORT_H
#include <stddef.h>
typedef struct { int fd; int timeout_ms; int failed; } pf_serial;
typedef struct { pf_serial serial; const char *path; int timeout_ms; } pf_serial_reconnect;
int pf_serial_reconnect_exchange(void *ctx,const char *cmd,char *reply,size_t cap);
int pf_serial_open(pf_serial *s, const char *path, int timeout_ms);
void pf_serial_close(pf_serial *s);
int pf_serial_exchange(void *ctx,const char *cmd,char *reply,size_t cap);
#endif
