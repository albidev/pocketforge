#ifndef PF_SERVICE_TLS_H
#define PF_SERVICE_TLS_H
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
typedef struct {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    mbedtls_x509_crt ca;
    mbedtls_ctr_drbg_context rng;
    mbedtls_entropy_context entropy;
    int verified;
} pf_service_tls;
void pf_service_tls_init(pf_service_tls *);
void pf_service_tls_free(pf_service_tls *);
int pf_service_tls_connect(pf_service_tls *,const char *,const unsigned char *,size_t,void *,mbedtls_ssl_send_t *,mbedtls_ssl_recv_t *,int);
#endif
