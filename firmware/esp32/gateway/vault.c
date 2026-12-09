#include "vault.h"
static int valid_ref(const char *s){
    if(!s)return 0;
    unsigned n=0;
    for(;n<16&&s[n];n++){
        char c=s[n];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return 0;
    }
    return n>0&&n<16;
}
static int allowed(const pf_vault_backend *b,int authorized,const char *ref){
    return authorized==1&&valid_ref(ref)&&b&&b->protected_storage&&b->protected_storage(b->ctx)==1;
}
int pf_vault_put(const pf_vault_backend *b,int authorized,const char *ref,unsigned char *secret,size_t n){
    if(!secret||!n||n>PF_VAULT_SECRET_MAX)return -1;
    int rc=-1;
    if(allowed(b,authorized,ref)&&b->put)rc=b->put(b->ctx,ref,secret,n)==0?0:-2;
    volatile unsigned char *p=secret;for(size_t i=0;i<n;i++)p[i]=0;
    return rc;
}
int pf_vault_remove(const pf_vault_backend *b,int authorized,const char *ref){
    if(!allowed(b,authorized,ref)||!b->remove)return -1;
    return b->remove(b->ctx,ref)==0?0:-2;
}
