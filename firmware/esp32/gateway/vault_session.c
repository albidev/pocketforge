#include "vault_session.h"
#define SESSION_MS 60000u
void pf_vault_session_end(pf_vault_session *s){if(s){s->active=0;s->started=0;}}
int pf_vault_session_begin(pf_vault_session *s,uint32_t now,int authenticated){
    if(!s)return -1;
    pf_vault_session_end(s);
    if(authenticated!=1)return -1;
    s->started=now;s->active=1;return 0;
}
static int consume(pf_vault_session *s,uint32_t now){
    int ok=s&&s->active==1&&(uint32_t)(now-s->started)<SESSION_MS;
    pf_vault_session_end(s);return ok;
}
int pf_vault_session_put(pf_vault_session *s,uint32_t now,const pf_vault_backend *b,const char *ref,unsigned char *secret,size_t n){
    return pf_vault_put(b,consume(s,now),ref,secret,n);
}
int pf_vault_session_remove(pf_vault_session *s,uint32_t now,const pf_vault_backend *b,const char *ref){
    return pf_vault_remove(b,consume(s,now),ref);
}
