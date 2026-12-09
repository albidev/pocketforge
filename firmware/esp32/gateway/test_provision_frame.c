#include "provision_frame.h"
#include <assert.h>
int main(void){
    pf_provision_frame f={0};
    assert(pf_provision_frame_begin(&f,0,273)<0);
    assert(!pf_provision_frame_begin(&f,0,17));
    assert(!pf_provision_frame_append(&f,1,0,"01020304"));
    assert(!pf_provision_frame_complete(&f,1));
    assert(pf_provision_frame_append(&f,2,0,"00")<0&&!f.active&&!f.bytes[0]);
    assert(!pf_provision_frame_begin(&f,0,17));
    assert(!pf_provision_frame_append(&f,1,0,"0102030405060708090a0b0c0d0e0f1011"));
    assert(pf_provision_frame_complete(&f,2));
    assert(!pf_provision_frame_complete(&f,60000));
    assert(pf_provision_frame_append(&f,2,17,"00")<0&&!f.active);
    assert(!pf_provision_frame_begin(&f,0,17));
    assert(pf_provision_frame_append(&f,1,0,"01zz")<0&&!f.bytes[0]);
    return 0;
}
