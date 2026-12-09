#include "tls_transport.h"
#include "mbedtls/ssl.h"
#include <limits.h>
void pf_tls_transport_deadline(pf_tls_transport *t,unsigned ms){
    t->started=xTaskGetTickCount();t->budget=pdMS_TO_TICKS(ms);
}
int pf_tls_transport_open(pf_tls_transport *t,microlink_t *ml,uint32_t ip,uint16_t port){
    if(!t||!ml||!port||t->socket||!microlink_is_connected(ml))return -1;
    t->socket=microlink_tcp_connect(ml,ip,port,2000);
    if(!t->socket)return -1;
    pf_tls_transport_deadline(t,10000);return 0;
}
void pf_tls_transport_close(pf_tls_transport *t){
    if(t&&t->socket){microlink_tcp_close(t->socket);t->socket=NULL;}
}
static int expired(pf_tls_transport *t){
    return !t||!t->socket||!t->budget||xTaskGetTickCount()-t->started>=t->budget;
}
int pf_tls_transport_send(void *ctx,const unsigned char *buf,size_t n){
    pf_tls_transport *t=ctx;
    if(expired(t))return MBEDTLS_ERR_SSL_TIMEOUT;
    if(!buf||n>INT_MAX)return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    if(!n)return 0;
    if(microlink_tcp_send(t->socket,buf,n)!=ESP_OK)return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    return expired(t)?MBEDTLS_ERR_SSL_TIMEOUT:(int)n;
}
int pf_tls_transport_recv(void *ctx,unsigned char *buf,size_t n){
    pf_tls_transport *t=ctx;
    if(!buf||n>INT_MAX)return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    if(!n)return 0;
    while(!expired(t)){
        int got=microlink_tcp_recv(t->socket,buf,n,100);
        if(got<0||got>(int)n)return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
        if(got>0)return expired(t)?MBEDTLS_ERR_SSL_TIMEOUT:got;
        vTaskDelay(1);
    }
    return MBEDTLS_ERR_SSL_TIMEOUT;
}
