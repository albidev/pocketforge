#include "pf_owner_key.h"
#include <assert.h>
#include <string.h>
int main(void){
    pf_keyboard k={0};unsigned char out[32]={0};
    memcpy(k.value,"0123456789abcdefABCDEF0123456789",33);k.length=32;
    assert(pf_owner_decode_half(&k,out));
    assert(out[0]==1&&out[7]==0xef&&out[8]==0xab&&out[15]==0x89);
    memset(out,42,sizeof out);
    k.value[31]='g';assert(!pf_owner_decode_half(&k,out));
    k.length=31;assert(!pf_owner_decode_half(&k,out));
    for(unsigned i=0;i<sizeof out;i++)assert(out[i]==42);
    return 0;
}
