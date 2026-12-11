/* Isolated synthetic pthread diagnostic. No USB, network or device access. */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUARD UINT32_C(0x5a17c0de)
typedef struct {
    uint32_t before;
    pthread_mutex_t value;
    uint32_t after;
} guarded_mutex;
typedef struct {
    uint32_t before;
    pthread_cond_t value;
    uint32_t after;
} guarded_cond;
typedef struct {
    uint32_t before;
    pthread_t value;
    uint32_t after;
} guarded_thread;
typedef struct {
    guarded_mutex mutex;
    guarded_cond cond;
    unsigned ready, proceed, completed;
} fixture;
static void check(int ok,const char *label){
    if(!ok){fprintf(stderr,"FAIL %s\n",label);abort();}
}
static void guards(const fixture *f,const guarded_thread *t){
    check(f->mutex.before==GUARD&&f->mutex.after==GUARD,"mutex guards");
    check(f->cond.before==GUARD&&f->cond.after==GUARD,"condition guards");
    check(t->before==GUARD&&t->after==GUARD,"thread guards");
}
static void *run(void *arg){
    fixture *f=arg;
    check(!pthread_mutex_lock(&f->mutex.value),"worker lock");
    f->ready=1;
    check(!pthread_cond_signal(&f->cond.value),"worker ready signal");
    while(!f->proceed)
        check(!pthread_cond_wait(&f->cond.value,&f->mutex.value),"worker wait");
    f->completed=1;
    check(!pthread_mutex_unlock(&f->mutex.value),"worker unlock");
    return arg;
}
int main(void){
    printf("pthread_t=%zu mutex=%zu cond=%zu\n",sizeof(pthread_t),
           sizeof(pthread_mutex_t),sizeof(pthread_cond_t));
    for(unsigned i=0;i<32;i++){
        fixture f;
        guarded_thread t;
        memset(&f,0,sizeof f);memset(&t,0,sizeof t);
        f.mutex.before=f.mutex.after=f.cond.before=f.cond.after=t.before=t.after=GUARD;
        check(!pthread_mutex_init(&f.mutex.value,0),"mutex init");
        check(!pthread_cond_init(&f.cond.value,0),"condition init");
        guards(&f,&t);
        check(!pthread_mutex_lock(&f.mutex.value),"owner lock");
        check(!pthread_create(&t.value,0,run,&f),"thread create");
        while(!f.ready)
            check(!pthread_cond_wait(&f.cond.value,&f.mutex.value),"owner wait");
        f.proceed=1;
        check(!pthread_cond_signal(&f.cond.value),"owner proceed signal");
        check(!pthread_mutex_unlock(&f.mutex.value),"owner unlock");
        void *result=0;
        check(!pthread_join(t.value,&result),"thread join");
        check(result==&f&&f.completed,"completion");
        guards(&f,&t);
        check(!pthread_cond_destroy(&f.cond.value),"condition destroy");
        check(!pthread_mutex_destroy(&f.mutex.value),"mutex destroy");
        guards(&f,&t);
    }
    puts("PASS isolated pthread probe: 32/32 create, wait, signal, join, destroy and guard cycles");
    return 0;
}
