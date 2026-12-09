#include "device_proof.h"
#include <assert.h>
int main(void){
    unsigned char key[32],client[32],device[32],proof[32],iv[32];
    memset(key,42,32);memset(client,1,32);memset(device,2,32);
    assert(!pf_device_proof(key,client,device,proof));
    assert(!pf_device_verify(key,client,device,proof));
    assert(!pf_device_iv(key,client,device,iv));
    assert(memcmp(proof,iv,32));
    client[0]^=1;assert(pf_device_verify(key,client,device,proof));client[0]^=1;
    device[0]^=1;assert(pf_device_verify(key,client,device,proof));device[0]^=1;
    key[0]^=1;assert(pf_device_verify(key,client,device,proof));key[0]^=1;
    proof[0]^=1;assert(pf_device_verify(key,client,device,proof));
    return 0;
}
