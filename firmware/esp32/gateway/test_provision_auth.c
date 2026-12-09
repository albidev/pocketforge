#include "provision_auth.h"
#include <assert.h>
#include <string.h>
static int random_bytes(void *ctx,unsigned char *p,size_t n){(void)ctx;memset(p,42,n);return 0;}
static int verify(void *ctx,const unsigned char *p,size_t n,const unsigned char *tag,size_t t){
    (void)ctx;assert(n==48&&t==32&&!memcmp(p,"PF-VAULT-AUTH-V1",16)&&p[16]==42);return tag[0]==7;
}
int main(void){
    pf_provision_auth s={0};unsigned char nonce[32],tag[32]={7};
    assert(!pf_provision_challenge(&s,100,random_bytes,0,nonce)&&nonce[0]==42);
    assert(!pf_provision_authenticate(&s,101,verify,0,tag));
    assert(pf_provision_authenticate(&s,102,verify,0,tag)<0);
    assert(!pf_provision_challenge(&s,100,random_bytes,0,nonce));
    assert(pf_provision_authenticate(&s,60100,verify,0,tag)<0);
    assert(!pf_provision_challenge(&s,100,random_bytes,0,nonce));tag[0]=0;
    assert(pf_provision_authenticate(&s,101,verify,0,tag)<0);tag[0]=7;
    assert(pf_provision_authenticate(&s,102,verify,0,tag)<0);
    return 0;
}
