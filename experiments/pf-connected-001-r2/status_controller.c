#include "status_controller.h"

void pf_status_controller_init(pf_status_controller *c){
    *c=(pf_status_controller){0};
    pf_status_poll_init(&c->policy);
}
static void project(pf_status_controller *c){
    pf_status_poll *p=&c->policy;
    c->snapshot=(pf_usb_snapshot){0};
    c->ui=(pf_status_ui){0};
    if(!p->valid||!pf_status_poll_fresh(p))c->cached=(pf_status_sample){0};
    if(!c->active)return;
    c->snapshot.candidate=PF_USB_UNKNOWN;
    if(!p->eligible){
        c->ui.phase=PF_STATUS_UI_PAUSED;
    }else if(p->valid&&!pf_status_poll_fresh(p)){
        c->ui.phase=PF_STATUS_UI_STALE;
    }else if(p->pending&&p->accept_result
#ifdef PF_R2_WALK_TEST
             &&!pf_status_poll_fresh(p)
#endif
    ){
        c->ui.phase=PF_STATUS_UI_REFRESHING;
    }else if(p->paused){
        c->ui.phase=PF_STATUS_UI_PAUSED;
    }else if(pf_status_poll_fresh(p)){
        c->ui.phase=PF_STATUS_UI_LIVE;
        c->ui.sample_age_s=(unsigned)((p->now-p->sample_time)/1000u);
        c->snapshot.net_result=PF_NET_VALID;
        c->snapshot.net=c->cached.net;
        c->snapshot.wifi_detail=c->cached.wifi;
        /* The typed sample does not itself establish USB inventory. */
    }else c->ui.phase=PF_STATUS_UI_WAITING;
}
void pf_status_controller_step(pf_status_controller *c,pf_status_worker *w,
                               pf_poll_view view,int gate,int awake,int board_present,
                               int manual,uint64_t now){
    pf_status_poll *p=&c->policy;
    if(view<PF_POLL_WIFI||view>PF_POLL_DETAILS)view=PF_POLL_NONE;
    int ready=w&&w->initialized;
    c->active=gate&&view!=PF_POLL_NONE;
    pf_status_poll_context(p,view,gate&&awake,board_present,ready,now);
    if(ready&&p->pending&&!p->accept_result)pf_status_worker_cancel(w);
#ifdef PF_R2_WALK_TEST
    if(!p->eligible){c->prepared_retry=0;c->error=PF_NET_NOT_TESTED;}
#endif
    pf_status_work_result r;
    if(ready&&pf_status_worker_take(w,&r)){
        int matching=p->pending&&r.ticket==p->ticket&&r.view==p->view;
        int ok=matching&&r.outcome==PF_STATUS_WORK_OK;
        #ifdef PF_R2_WALK_TEST
        int prepared=matching&&r.outcome==PF_STATUS_WORK_PREPARED&&
            c->prepared_retry<PF_WALK_PREPARED_RETRIES;
        int fresh=pf_status_poll_fresh(p);
        if(p->pending&&pf_status_poll_complete(p,p->ticket,ok,now)){
            if(ok){c->cached=r.sample;c->prepared_retry=0;c->error=PF_NET_NOT_TESTED;}
            else if(prepared){
                /* Up to two retries after confirmed cleanup; retain
                 * the original timestamp, never manufacture a fresh sample. */
                ++c->prepared_retry;p->paused=0;p->valid=fresh;
            }else if(matching){
#ifdef PF_R2_CONTINUOUS_POLL
                c->error=r.outcome==PF_STATUS_WORK_PREPARED?PF_NET_PREP_RETRY_LIMIT:r.error;
#else
                c->error=r.outcome==PF_STATUS_WORK_PREPARED?PF_NET_PREP_LIMIT:r.error;
#endif
            }
        }
        #else
        if(p->pending&&pf_status_poll_complete(p,p->ticket,ok,now)&&ok)
            c->cached=r.sample;
        #endif
    }
    if(ready&&c->active){
#ifdef PF_R2_CONTINUOUS_POLL
        /* A separate operation after confirmed drain/release/close, not a
         * resend on the dirty transaction. Do not wait a full poll period
         * for a known preparation-only result. Keep the two-retry budget. */
        if(c->prepared_retry&&!p->paused&&!p->pending&&p->eligible&&
           p->now>=p->last_completion&&p->now-p->last_completion>=PF_CONTINUOUS_PREP_RECHECK_MS)
            manual=1;
#endif
        uint64_t ticket=pf_status_poll_request(p,manual);
        if(ticket&&!pf_status_worker_submit(w,view,ticket))
            (void)pf_status_poll_complete(p,ticket,0,now);
    }
    project(c);
}
int pf_status_controller_apply(const pf_status_controller *c,pf_connected_menu *m){
    if(!m||!m->usb_discovery_only||m->page<7||m->page>9)return 0;
    if(!c->active){
        if(m->status_ui.phase==PF_STATUS_UI_MANUAL)return 0;
        m->status_ui=(pf_status_ui){0};m->usb=(pf_usb_snapshot){0};
        return 1;
    }
    unsigned page=c->policy.view==PF_POLL_WIFI?7u:
                  c->policy.view==PF_POLL_TAILNET?8u:
                  c->policy.view==PF_POLL_DETAILS?9u:0u;
    if(!page||m->page!=page)return 0;
    m->status_ui=c->ui;
    m->usb=c->snapshot;
    return 1;
}
