#define _POSIX_C_SOURCE 200809L
#include "sleep_observer.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

/* The writable segment is our own private synthetic fixture, never stock. */
int main(void){
    char path[]="/tmp/pf-sleep-test.XXXXXX";
    int fd=mkstemp(path);assert(fd>=0&&!close(fd));
    key_t k=ftok(path,0x61);assert(k!=(key_t)-1&&k!=IPC_PRIVATE);
    pf_sleep_observer s={0};
    assert(pf_sleep_observer_sample(&s)==PF_SLEEP_UNKNOWN);
    assert(!pf_sleep_observer_attach(&s,path));
    assert(shmget(k,0,0)<0);
    int id=shmget(k,8,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);
    assert(!pf_sleep_observer_attach(&s,path));
    assert(!shmctl(id,IPC_RMID,0));
    id=shmget(k,4,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);
    volatile uint32_t *p=shmat(id,0,0);assert(p!=(void *)-1);
    *p=0;assert(pf_sleep_observer_attach(&s,path));
    assert(!pf_sleep_observer_attach(&s,path));
    assert(pf_sleep_observer_sample(&s)==PF_SLEEP_FLAG_CLEAR&&*p==0);
    *p=2;assert(pf_sleep_observer_sample(&s)==PF_SLEEP_FLAG_SET&&*p==2);
    *p=5;assert(pf_sleep_observer_sample(&s)==PF_SLEEP_FLAG_CLEAR&&*p==5);
    *p=7;assert(pf_sleep_observer_sample(&s)==PF_SLEEP_FLAG_SET&&*p==7);
    assert(pf_sleep_observer_detach(&s)&&pf_sleep_observer_detach(&s));
    assert(pf_sleep_observer_sample(&s)==PF_SLEEP_UNKNOWN&&*p==7);
    assert(!shmdt((const void *)p)&&!shmctl(id,IPC_RMID,0)&&!unlink(path));
    puts("PASS read-only sleep observer: absent/wrong size, bit transitions, detach, no mutation");
    return 0;
}
