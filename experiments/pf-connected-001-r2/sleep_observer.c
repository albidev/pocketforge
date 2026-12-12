#include "sleep_observer.h"
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stddef.h>

_Static_assert(sizeof(uint32_t)==4,"expected four-byte word");
bool pf_sleep_observer_attach(pf_sleep_observer *s,const char *path){
    if(!s||s->word||!path||!*path)return false;
    key_t key=ftok(path,0x61);
    if(key==(key_t)-1||key==IPC_PRIVATE)return false;
    int id=shmget(key,0,0);
    if(id<0)return false;
    struct shmid_ds ds;
    if(shmctl(id,IPC_STAT,&ds)<0||ds.shm_segsz!=4)return false;
    void *p=shmat(id,NULL,SHM_RDONLY);
    if(p==(void *)-1)return false;
    s->word=p;return true;
}
pf_sleep_flag pf_sleep_observer_sample(const pf_sleep_observer *s){
    if(!s||!s->word)return PF_SLEEP_UNKNOWN;
    return (*s->word&UINT32_C(2))?PF_SLEEP_FLAG_SET:PF_SLEEP_FLAG_CLEAR;
}
bool pf_sleep_observer_detach(pf_sleep_observer *s){
    if(!s)return false;
    if(!s->word)return true;
    if(shmdt((const void *)s->word)<0)return false;
    s->word=NULL;return true;
}
