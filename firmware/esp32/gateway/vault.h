#ifndef PF_VAULT_H
#define PF_VAULT_H
#include <stddef.h>
#define PF_VAULT_SECRET_MAX 256
typedef struct {
    void *ctx;
    int (*protected_storage)(void *);
    int (*put)(void *,const char *,const unsigned char *,size_t);
    int (*remove)(void *,const char *);
} pf_vault_backend;
/* Internal API only. Provisioning authorization must be established by caller. */
int pf_vault_put(const pf_vault_backend *,int authorized,const char *,unsigned char *,size_t);
int pf_vault_remove(const pf_vault_backend *,int authorized,const char *);
#endif
