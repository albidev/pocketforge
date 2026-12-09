#include "vault.h"
#include <assert.h>
typedef struct {int protected, writes, fail;} mock;
static int status(void *p){return ((mock*)p)->protected;}
static int put(void *p,const char *ref,const unsigned char *s,size_t n){
    mock *m=p;assert(ref&&n==1&&s[0]==42);m->writes++;return m->fail;
}
static int remove_ref(void *p,const char *ref){mock *m=p;assert(ref);m->writes++;return m->fail;}
int main(void){
    mock m={0};pf_vault_backend b={&m,status,put,remove_ref};unsigned char s=42;
    assert(pf_vault_put(&b,1,"hermes",&s,1)==-1&&!s&&!m.writes);
    m.protected=1;s=42;assert(pf_vault_put(&b,0,"hermes",&s,1)==-1&&!s&&!m.writes);
    s=42;assert(!pf_vault_put(&b,1,"hermes",&s,1)&&!s&&m.writes==1);
    m.fail=1;s=42;assert(pf_vault_put(&b,1,"hermes",&s,1)==-2&&!s&&m.writes==2);
    assert(pf_vault_remove(&b,1,"bad/ref")==-1&&m.writes==2);
    assert(pf_vault_remove(&b,1,"hermes")==-2&&m.writes==3);
    return 0;
}
