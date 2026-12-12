#define _POSIX_C_SOURCE 200809L
#include "sleep_guard.h"
#include <time.h>

static void capture(pf_sleep_guard *s){
    pf_sleep_flag flag=pf_sleep_observer_sample(&s->observer);
    if(flag==PF_SLEEP_FLAG_SET||(flag==PF_SLEEP_UNKNOWN&&s->sample.flag==PF_SLEEP_FLAG_CLEAR))
        s->sample.interrupted=true;
    s->sample.flag=flag;
}
static void *run(void *arg){
    pf_sleep_guard *s=arg;
    const struct timespec delay={0,100000000};
    for(;;){
        pthread_mutex_lock(&s->lock);
        if(s->stop){pthread_mutex_unlock(&s->lock);break;}
        capture(s);
        pthread_mutex_unlock(&s->lock);
        (void)nanosleep(&delay,0);
    }
    return 0;
}
bool pf_sleep_guard_start(pf_sleep_guard *s,const char *path){
    if(!s||s->running||s->observer.word)return false;
    s->sample=(pf_sleep_guard_sample){0};s->stop=false;
    if(!pf_sleep_observer_attach(&s->observer,path))return false;
    if(pthread_mutex_init(&s->lock,0)){(void)pf_sleep_observer_detach(&s->observer);return false;}
    capture(s);
    if(pthread_create(&s->thread,0,run,s)){
        pthread_mutex_destroy(&s->lock);
        (void)pf_sleep_observer_detach(&s->observer);
        return false;
    }
    s->running=true;
    return true;
}
void pf_sleep_guard_stop(pf_sleep_guard *s){
    if(!s)return;
    if(s->running){
        pthread_mutex_lock(&s->lock);s->stop=true;pthread_mutex_unlock(&s->lock);
        pthread_join(s->thread,0);pthread_mutex_destroy(&s->lock);
        s->running=false;
    }
    (void)pf_sleep_observer_detach(&s->observer);
    s->sample=(pf_sleep_guard_sample){0};
}
pf_sleep_guard_sample pf_sleep_guard_observe(pf_sleep_guard *s,bool consume){
    if(!s||!s->running)return (pf_sleep_guard_sample){0};
    pthread_mutex_lock(&s->lock);
    if(consume)capture(s);
    pf_sleep_guard_sample result=s->sample;
    if(consume)s->sample.interrupted=false;
    pthread_mutex_unlock(&s->lock);
    return result;
}
