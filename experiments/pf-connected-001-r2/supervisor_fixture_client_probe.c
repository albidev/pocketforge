#define _POSIX_C_SOURCE 200809L
/* Host-only executable for the synthetic process integration test. */
#include "supervisor_fixture_client.h"
#include "monotonic_clock.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
int main(int argc,char **argv){
    assert(argc==2);
    int fd=atoi(argv[1]);assert(fd>=3);
    pf_fixture_client c={0};pf_supervisor_reply r;
    uint64_t now;assert(pf_monotonic_ms(&now));
    assert(pf_fixture_client_open(&c,fd,1,now));
    const struct timespec delay={0,1000000};
    bool begun=false;
    for(;;){
        assert(pf_monotonic_ms(&now));
        pf_fixture_client_event e=pf_fixture_client_step(&c,true,true,now,&r);
        if(e==PF_FC_IDLE&&!begun){
            assert(pf_fixture_client_begin(&c,PF_POLL_DETAILS,now));begun=true;
        }else if(e==PF_FC_RESULT){
            assert(r.outcome==PF_STATUS_WORK_OK&&r.sample.wifi.ip==0xc0000202u);
            puts("PASS real C client to synthetic standalone supervisor");
            pf_fixture_client_close(&c);return 0;
        }else if(e==PF_FC_DENIED||e==PF_FC_DISCONNECTED){
            pf_fixture_client_close(&c);return 1;
        }
        nanosleep(&delay,0);
    }
}
