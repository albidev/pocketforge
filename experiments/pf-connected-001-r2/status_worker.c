#include "status_worker.h"

enum { SLOT_IDLE, SLOT_QUEUED, SLOT_RUNNING, SLOT_DONE };

static int known(pf_conn_state state){
    return state==PF_CONN_UP||state==PF_CONN_DOWN;
}
static int sample_valid(pf_poll_view view,pf_status_sample *s){
    pf_net_report *n=&s->net;
    if(!known(n->associated)||!known(n->ip)||!known(n->tailnet)||
       (n->ip==PF_CONN_UP&&n->associated!=PF_CONN_UP)||
       (n->tailnet==PF_CONN_UP&&n->ip!=PF_CONN_UP))return 0;
    if(view!=PF_POLL_DETAILS){
        s->wifi=(pf_wifi_detail){0};return 1;
    }
    const pf_wifi_detail *d=&s->wifi;
    return (d->rssi<=127||d->rssi==255)&&(d->auth<=4||d->auth==255)&&
        (n->associated==PF_CONN_UP||(d->rssi==255&&d->auth==255))&&
        (n->ip==PF_CONN_UP?d->ip!=0:!(d->ip||d->gateway||d->mask||d->dns));
}
static void finish(pf_status_worker *w,pf_status_work_outcome outcome,
                   const pf_status_sample *sample){
    w->slot.outcome=outcome;
#ifdef PF_R2_WALK_TEST
    w->slot.error=PF_NET_NOT_TESTED;
#endif
    w->slot.sample=outcome==PF_STATUS_WORK_OK&&sample?*sample:(pf_status_sample){0};
    w->state=SLOT_DONE;
}
static void *run(void *arg){
    pf_status_worker *w=arg;
    pthread_mutex_lock(&w->lock);
    while(!w->stopping){
        while(!w->stopping&&w->state!=SLOT_QUEUED)
            pthread_cond_wait(&w->wake,&w->lock);
        if(w->stopping)break;
        pf_poll_view view=w->slot.view;
        w->state=SLOT_RUNNING;
        pthread_mutex_unlock(&w->lock);

        pf_status_sample sample={0};
        int result=w->source(w->context,view,&sample);
        int ok=result==1&&sample_valid(view,&sample);

        pthread_mutex_lock(&w->lock);
        if(w->cancelled||w->stopping)finish(w,PF_STATUS_WORK_CANCELLED,0);
        else {
#ifdef PF_R2_WALK_TEST
            if(result==PF_STATUS_SOURCE_PREPARED)finish(w,PF_STATUS_WORK_PREPARED,0);
            else
#endif
            finish(w,ok?PF_STATUS_WORK_OK:PF_STATUS_WORK_FAILED,&sample);
#ifdef PF_R2_WALK_TEST
            if(w->slot.outcome==PF_STATUS_WORK_FAILED){
                switch(result){
                    case -PF_NET_UNAVAILABLE:case -PF_NET_PREP_LIMIT:case -PF_NET_IO_ERROR:
                    case -PF_NET_INVALID_REPLY:case -PF_NET_CLEANUP_UNKNOWN:case -PF_NET_UNSUPPORTED:
                        w->slot.error=(pf_net_result)(-result);break;
                    case 1:w->slot.error=PF_NET_INVALID_REPLY;break;
                    default:break;
                }
            }
#endif
        }
    }
    pthread_mutex_unlock(&w->lock);
    return 0;
}
int pf_status_worker_init(pf_status_worker *w,pf_status_sample_source source,void *context){
    if(!w||!source)return 0;
    *w=(pf_status_worker){0};
    w->source=source;w->context=context;
    if(pthread_mutex_init(&w->lock,0))return 0;
    if(pthread_cond_init(&w->wake,0)){
        pthread_mutex_destroy(&w->lock);return 0;
    }
    if(pthread_create(&w->thread,0,run,w)){
        pthread_cond_destroy(&w->wake);pthread_mutex_destroy(&w->lock);return 0;
    }
    w->initialized=1;
    return 1;
}
int pf_status_worker_submit(pf_status_worker *w,pf_poll_view view,uint64_t ticket){
    if(!w||!w->initialized||!ticket||view<PF_POLL_WIFI||view>PF_POLL_DETAILS)return 0;
    pthread_mutex_lock(&w->lock);
    int ok=!w->stopping&&w->state==SLOT_IDLE;
    if(ok){
        w->slot=(pf_status_work_result){.ticket=ticket,.view=view};
        w->cancelled=0;w->state=SLOT_QUEUED;
        pthread_cond_signal(&w->wake);
    }
    pthread_mutex_unlock(&w->lock);
    return ok;
}
void pf_status_worker_cancel(pf_status_worker *w){
    if(!w||!w->initialized)return;
    pthread_mutex_lock(&w->lock);
    if(w->state!=SLOT_IDLE){
        w->cancelled=1;
        if(w->state!=SLOT_RUNNING)finish(w,PF_STATUS_WORK_CANCELLED,0);
    }
    pthread_mutex_unlock(&w->lock);
}
int pf_status_worker_take(pf_status_worker *w,pf_status_work_result *out){
    if(!w||!w->initialized||!out)return 0;
    pthread_mutex_lock(&w->lock);
    int ok=w->state==SLOT_DONE;
    if(ok){
        *out=w->slot;w->slot=(pf_status_work_result){0};
        w->state=SLOT_IDLE;w->cancelled=0;
    }
    pthread_mutex_unlock(&w->lock);
    return ok;
}
void pf_status_worker_destroy(pf_status_worker *w){
    if(!w||!w->initialized)return;
    pthread_mutex_lock(&w->lock);
    w->stopping=1;w->cancelled=1;
    pthread_cond_signal(&w->wake);
    pthread_mutex_unlock(&w->lock);
    pthread_join(w->thread,0);
    pthread_cond_destroy(&w->wake);
    pthread_mutex_destroy(&w->lock);
    *w=(pf_status_worker){0};
}
