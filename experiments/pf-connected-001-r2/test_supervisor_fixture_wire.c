#include "supervisor_fixture_wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    unsigned char request[17]={1,PF_FIX_BEGIN,PF_POLL_DETAILS};
    pf_fixture_request r;
    assert(pf_fixture_decode(request,16,&r)&&r.op==PF_FIX_BEGIN&&r.view==PF_POLL_DETAILS&&!r.ticket);
    assert(!pf_fixture_decode(request,17,&r)&&!r.op);
    assert(!pf_fixture_decode(request,15,&r));
    request[3]=1;assert(!pf_fixture_decode(request,16,&r));request[3]=0;
    request[2]=4;assert(!pf_fixture_decode(request,16,&r));request[2]=0;
    request[1]=PF_FIX_CANCEL;assert(!pf_fixture_decode(request,16,&r));
    request[4]=1;request[11]=0x80;
    assert(pf_fixture_decode(request,16,&r)&&r.ticket==UINT64_C(0x8000000000000001));
    request[15]=1;assert(!pf_fixture_decode(request,16,&r));
    request[15]=0;request[0]=2;assert(!pf_fixture_decode(request,16,&r));
    unsigned char out[64];
    pf_supervisor_reply reply={.token={1,2,UINT64_C(0x8000000000000001),PF_POLL_DETAILS},.outcome=PF_STATUS_WORK_OK,
        .sample={.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_DOWN},
                 .wifi={.ip=0xc0000202u,.rssi=60,.auth=1}}};
    pf_fixture_reply(out,PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,2,&reply);
    assert(out[0]==1&&out[1]==PF_FIX_POLL&&out[2]==PF_FIX_RESULT&&out[3]==PF_SUP_IDLE);
    assert(out[4]==1&&out[12]==2&&out[20]==1&&out[27]==0x80&&out[28]==PF_POLL_DETAILS);
    assert(out[29]==PF_STATUS_WORK_OK&&out[30]==PF_CONN_UP&&out[32]==PF_CONN_DOWN);
    assert(out[33]==60&&out[34]==1&&out[35]==0&&out[36]==2&&out[39]==0xc0);
    for(unsigned i=52;i<64;i++)assert(!out[i]);
    reply.outcome=PF_STATUS_WORK_FAILED;
    pf_fixture_reply(out,PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,1,2,&reply);
    for(unsigned i=30;i<64;i++)assert(!out[i]);
    pf_fixture_reply(out,PF_FIX_BEGIN,PF_FIX_OK,PF_SUP_BUSY,1,2,&reply);
    for(unsigned i=29;i<64;i++)assert(!out[i]);
    puts("PASS private fixture packet format: exact lengths, validation, endian and zeroed error payload");
    return 0;
}
