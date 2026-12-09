#include "vault_session.h"
#include <assert.h>
static int protected_storage(void *ctx){(void)ctx;return 1;}
static int put(void *ctx,const char *ref,const unsigned char *v,size_t n){(void)ref;assert(n==1&&v[0]==42);++*(int*)ctx;return 0;}
int main(void){
    int writes=0;pf_vault_backend b={&writes,protected_storage,put,0};pf_vault_session s={0};unsigned char v=42;
    assert(pf_vault_session_begin(&s,0,0)<0);
    assert(pf_vault_session_put(&s,1,&b,"hermes",&v,1)<0&&!v&&!writes);
    assert(!pf_vault_session_begin(&s,100,1));v=42;
    assert(!pf_vault_session_put(&s,101,&b,"hermes",&v,1)&&!v&&writes==1);
    v=42;assert(pf_vault_session_put(&s,102,&b,"hermes",&v,1)<0&&!v&&writes==1);
    assert(!pf_vault_session_begin(&s,100,1));v=42;
    assert(pf_vault_session_put(&s,60100,&b,"hermes",&v,1)<0&&!v&&writes==1);
    assert(!pf_vault_session_begin(&s,UINT32_MAX-10,1));v=42;
    assert(!pf_vault_session_put(&s,10,&b,"hermes",&v,1)&&writes==2);
    return 0;
}
