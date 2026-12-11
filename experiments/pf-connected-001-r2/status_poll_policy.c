#include "status_poll_policy.h"

void pf_status_poll_init(pf_status_poll *p){*p=(pf_status_poll){0};}
static void invalidate(pf_status_poll *p){
    p->valid=0;p->accept_result=0;p->paused=1;
}
static void clock_sample(pf_status_poll *p,uint64_t now){
    if(now<p->now){
        invalidate(p);
        p->last_completion=now;
    }
    p->now=now;
}
void pf_status_poll_context(pf_status_poll *p,pf_poll_view view,int awake,
                            int board_present,int worker_ready,uint64_t now){
    clock_sample(p,now);
    if(view<PF_POLL_WIFI||view>PF_POLL_DETAILS)view=PF_POLL_NONE;
    unsigned eligible=view!=PF_POLL_NONE&&awake&&board_present&&worker_ready;
    if(view!=p->view){
        invalidate(p);
        p->last_completion=now;
        /* New explicit foreground view starts its own five-second interval. */
        if(eligible)p->paused=0;
    }else if(!eligible&&p->eligible){
        invalidate(p);
    }
    /* Reappearance or resume on the same view requires a manual refresh.
     * Invalidated in-flight work still occupies the single slot until completion. */
    p->view=view;p->eligible=eligible;
    if(!eligible)invalidate(p);
}
uint64_t pf_status_poll_request(pf_status_poll *p,int manual){
    if(!p->eligible||p->pending||p->ticket==UINT64_MAX)return 0;
    if(!manual&&(p->paused||p->now-p->last_completion<PF_POLL_INTERVAL_MS))return 0;
    p->pending=1;p->accept_result=1;
    return ++p->ticket;
}
int pf_status_poll_complete(pf_status_poll *p,uint64_t ticket,int success,uint64_t now){
    clock_sample(p,now);
    if(!p->pending||!ticket||ticket!=p->ticket)return 0;
    p->pending=0;
    int accepted=p->eligible&&p->accept_result;
    p->accept_result=0;
    if(!accepted)return 0;
    p->last_completion=now;
    p->valid=success!=0;
    p->paused=!success;
    if(success)p->sample_time=now;
    return 1;
}
int pf_status_poll_fresh(const pf_status_poll *p){
    return p->eligible&&p->valid&&p->now>=p->sample_time&&
        p->now-p->sample_time<PF_POLL_STALE_MS;
}
