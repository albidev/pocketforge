#ifndef PF_TLS_TRANSPORT_H
#define PF_TLS_TRANSPORT_H
#include "microlink.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
typedef struct {
    microlink_tcp_socket_t *socket;
    TickType_t started,budget;
} pf_tls_transport;
int pf_tls_transport_open(pf_tls_transport *,microlink_t *,uint32_t,uint16_t);
void pf_tls_transport_close(pf_tls_transport *);
void pf_tls_transport_deadline(pf_tls_transport *,unsigned);
int pf_tls_transport_send(void *,const unsigned char *,size_t);
int pf_tls_transport_recv(void *,unsigned char *,size_t);
#endif
