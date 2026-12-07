#include "service_tls.h"
#include <string.h>
void pf_service_tls_init(pf_service_tls *t){
    memset(t,0,sizeof *t);
    mbedtls_ssl_init(&t->ssl);mbedtls_ssl_config_init(&t->config);
    mbedtls_x509_crt_init(&t->ca);mbedtls_ctr_drbg_init(&t->rng);mbedtls_entropy_init(&t->entropy);
}
void pf_service_tls_free(pf_service_tls *t){
    mbedtls_ssl_free(&t->ssl);mbedtls_ssl_config_free(&t->config);
    mbedtls_x509_crt_free(&t->ca);mbedtls_ctr_drbg_free(&t->rng);mbedtls_entropy_free(&t->entropy);
    t->verified=0;
}
/* One connection per initialized context. BIO must enforce bounded blocking.
 * clock_ready must reflect a trusted, validated wall clock, not just uptime. */
int pf_service_tls_connect(pf_service_tls *t,const char *host,const unsigned char *ca,size_t n,void *io,mbedtls_ssl_send_t *send,mbedtls_ssl_recv_t *recv,int clock_ready){
    if(!t||!host||!*host||!ca||!n||!io||!send||!recv||clock_ready!=1||t->verified)return -1;
    const unsigned char personalization[]="pocketforge-service-tls";
    if(mbedtls_ctr_drbg_seed(&t->rng,mbedtls_entropy_func,&t->entropy,personalization,sizeof personalization-1))return -1;
    if(mbedtls_x509_crt_parse(&t->ca,ca,n))return -1;
    if(mbedtls_ssl_config_defaults(&t->config,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))return -1;
    mbedtls_ssl_conf_authmode(&t->config,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&t->config,&t->ca,NULL);
    mbedtls_ssl_conf_rng(&t->config,mbedtls_ctr_drbg_random,&t->rng);
    if(mbedtls_ssl_setup(&t->ssl,&t->config)||mbedtls_ssl_set_hostname(&t->ssl,host))return -1;
    mbedtls_ssl_set_bio(&t->ssl,io,send,recv,NULL);
    if(mbedtls_ssl_handshake(&t->ssl)||mbedtls_ssl_get_verify_result(&t->ssl))return -1;
    t->verified=1;return 0;
}
