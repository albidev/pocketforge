#define _POSIX_C_SOURCE 200809L
#include "status_source.h"
#include <assert.h>
#include <stdatomic.h>
#include <time.h>

/* Test-only source: controllable gate, no USB device access. */
static atomic_int entered,release_read,mode,calls;
static atomic_uint test_rssi=60;
#ifdef PF_R2_WALK_TEST
static atomic_uint prepared_remaining;
__attribute__((visibility("default"))) void pf_test_async_prepared_count(unsigned n){atomic_store(&prepared_remaining,n);}
#endif
#define TEST_API __attribute__((visibility("default")))
TEST_API void pf_test_async_prepare(int m){
    atomic_store(&entered,0);atomic_store(&release_read,0);atomic_store(&mode,m);
}
TEST_API void pf_test_async_release(void){atomic_store(&release_read,1);}
TEST_API int pf_test_async_entered(void){return atomic_load(&entered);}
TEST_API int pf_test_async_calls(void){return atomic_load(&calls);}
TEST_API void pf_test_async_rssi(unsigned value){atomic_store(&test_rssi,value);}
int pf_status_local_source(void *context,pf_poll_view view,pf_status_sample *out){
    (void)context;
    assert(view>=PF_POLL_WIFI&&view<=PF_POLL_DETAILS);
    atomic_fetch_add(&calls,1);atomic_store(&entered,1);
    const struct timespec delay={0,1000000};
    for(unsigned i=0;i<5000&&!atomic_load(&release_read);i++)nanosleep(&delay,0);
    assert(atomic_load(&release_read));
    *out=(pf_status_sample){.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP}};
    if(view==PF_POLL_DETAILS)out->wifi=(pf_wifi_detail){
        .ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,
        .dns=0xc0000201u,.rssi=atomic_load(&test_rssi),.auth=1};
    if(atomic_load(&mode)==2)out->net.ip=PF_CONN_DOWN;
#ifdef PF_R2_WALK_TEST
    if(atomic_load(&mode)==3)return PF_STATUS_SOURCE_PREPARED;
    if(atomic_load(&mode)==4)return -PF_NET_IO_ERROR;
    if(atomic_load(&mode)==5)return -PF_NET_PREP_LIMIT;
    if(atomic_load(&prepared_remaining)){
        atomic_fetch_sub(&prepared_remaining,1);return PF_STATUS_SOURCE_PREPARED;
    }
#endif
    return atomic_load(&mode)!=1;
}
