#include "input_ipc.h"
#include <errno.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stddef.h>
_Static_assert(sizeof(uint32_t)==4, "32-bit words required");
bool pf_input_attach(struct pf_input_ipc *s, const char *path) {
    if (!s || !path || !*path) { errno=EINVAL; return false; }
    if (s->words) { errno=EBUSY; return false; }
    key_t key=ftok(path,0x61);
    if (key==(key_t)-1) return false;
    if (key==IPC_PRIVATE) { errno=EINVAL; return false; }
    int id=shmget(key,0,0);
    if (id<0) return false;
    struct shmid_ds ds;
    if (shmctl(id,IPC_STAT,&ds)<0) return false;
    if (ds.shm_segsz!=8) { errno=EINVAL; return false; }
    void *p=shmat(id,NULL,SHM_RDONLY);
    if (p==(void *)-1) return false;
    /* Do not accept the alternate 12-byte layout. */
    s->words=p;
    return true;
}
bool pf_input_sample(const struct pf_input_ipc *s, struct pf_input_sample *out) {
    if (!s || !s->words || !out) { errno=EINVAL; return false; }
    struct pf_input_sample v={s->words[0],s->words[1]};
    *out=v;
    return true;
}
bool pf_input_detach(struct pf_input_ipc *s) {
    if (!s) { errno=EINVAL; return false; }
    if (!s->words) return true;
    if (shmdt((const void *)s->words)<0) return false;
    s->words=NULL;
    return true;
}
