#define _POSIX_C_SOURCE 200809L
#include "input_ipc.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
static int segment=-1;
static char path[]="/tmp/pf-input-test.XXXXXX";
static void cleanup(void) {
    if(segment>=0) (void)shmctl(segment,IPC_RMID,NULL);
    (void)unlink(path);
}
static void remove_fixture(void) {
    assert(shmctl(segment,IPC_RMID,NULL)==0);segment=-1;
}
int main(void) {
    int fd=mkstemp(path); assert(fd>=0);assert(close(fd)==0);
    assert(atexit(cleanup)==0);
    key_t key=ftok(path,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    struct pf_input_ipc s={0};struct pf_input_sample v={0xdeadbeef,0xabcdef01};
    assert(!pf_input_attach(&s,NULL));assert(!pf_input_attach(&s,""));
    assert(!pf_input_sample(&s,&v));assert(v.word0==0xdeadbeef&&v.word1==0xabcdef01);
    assert(!pf_input_attach(&s,path));assert(errno==ENOENT);assert(!s.words);
    assert(shmget(key,0,0)==-1&&errno==ENOENT);
    puts("PASS missing segment remains missing");
    const size_t wrong[]={4,12};
    for(size_t i=0;i<sizeof wrong/sizeof wrong[0];i++) {
        segment=shmget(key,wrong[i],IPC_CREAT|IPC_EXCL|0600);assert(segment>=0);
        assert(!pf_input_attach(&s,path));assert(!s.words);
        struct shmid_ds ds;assert(shmctl(segment,IPC_STAT,&ds)==0);assert(ds.shm_nattch==0);
        remove_fixture();
    }
    puts("PASS wrong sizes refused (4 and 12 bytes)");
    segment=shmget(key,8,IPC_CREAT|IPC_EXCL|0600);assert(segment>=0);
    volatile uint32_t *producer=shmat(segment,NULL,0);assert(producer!=(void*)-1);
    producer[0]=0x200;producer[1]=0x100;
    assert(pf_input_attach(&s,path));assert(!pf_input_attach(&s,path)&&errno==EBUSY);
    assert(pf_input_sample(&s,&v));assert(v.word0==0x200&&v.word1==0x100);
    producer[0]=0x12345678;producer[1]=0x87654321;
    assert(pf_input_sample(&s,&v));assert(v.word0==0x12345678&&v.word1==0x87654321);
    assert(producer[0]==0x12345678&&producer[1]==0x87654321);
    assert(pf_input_detach(&s));assert(pf_input_detach(&s));assert(!s.words);
    assert(!pf_input_sample(&s,&v));
    assert(pf_input_attach(&s,path));assert(pf_input_detach(&s));
    assert(shmdt((const void*)producer)==0);
    struct shmid_ds ds;assert(shmctl(segment,IPC_STAT,&ds)==0);assert(ds.shm_nattch==0);
    remove_fixture();puts("PASS raw words, reattach, detach, producer preserved");
    puts("PF-INPUT-001 host PASS");return 0;
}
