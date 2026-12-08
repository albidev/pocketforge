#include "provision_crypto.h"
#include <assert.h>
#include <string.h>
/* Host-only link stub; entropy is never exercised by this test. */
void esp_fill_random(void *p,size_t n){(void)p;(void)n;assert(0);}
int main(int argc,char **argv){
    assert(argc==2&&strlen(argv[1])==64);
    pf_provision_crypto key={0};key.available=1;
    unsigned char msg[48],tag[32];
    for(unsigned i=0;i<32;i++)key.key[i]=(unsigned char)i;
    for(unsigned i=0;i<48;i++)msg[i]=(unsigned char)i;
    for(unsigned i=0;i<32;i++){
        unsigned a=(unsigned char)argv[1][2*i],b=(unsigned char)argv[1][2*i+1];
        tag[i]=(unsigned char)((a<='9'?a-'0':a-'a'+10)*16+(b<='9'?b-'0':b-'a'+10));
    }
    assert(pf_provision_crypto_verify(&key,msg,48,tag,32)==1);
    tag[0]^=1;assert(!pf_provision_crypto_verify(&key,msg,48,tag,32));tag[0]^=1;
    msg[0]^=1;assert(!pf_provision_crypto_verify(&key,msg,48,tag,32));msg[0]^=1;
    assert(!pf_provision_crypto_verify(&key,msg,47,tag,32));
    pf_provision_crypto_clear(&key);
    assert(!pf_provision_crypto_verify(&key,msg,48,tag,32));
    for(size_t i=0;i<sizeof key;i++)assert(!((unsigned char*)&key)[i]);
    return 0;
}
