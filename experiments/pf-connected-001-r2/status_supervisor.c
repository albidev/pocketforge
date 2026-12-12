#include "status_supervisor.h"

static bool view_valid(pf_poll_view v){return v>=PF_POLL_WIFI&&v<=PF_POLL_DETAILS;}
static bool token_valid(pf_status_token t){return t.epoch&&t.client&&t.ticket&&view_valid(t.view);}
static bool same(pf_status_token a,pf_status_token b){
    return token_valid(a)&&a.epoch==b.epoch&&a.client==b.client&&a.ticket==b.ticket&&a.view==b.view;
}
static bool known(pf_conn_state s){return s==PF_CONN_UP||s==PF_CONN_DOWN;}
static bool valid_sample(pf_poll_view v,const pf_status_sample *s){
    if(!s||!known(s->net.associated)||!known(s->net.ip)||!known(s->net.tailnet))return false;
    const pf_net_report *n=&s->net;
    if((n->ip==PF_CONN_UP&&n->associated!=PF_CONN_UP)||(n->tailnet==PF_CONN_UP&&n->ip!=PF_CONN_UP))return false;
    const pf_wifi_detail *d=&s->wifi;
    if(v!=PF_POLL_DETAILS)return !(d->ip||d->gateway||d->mask||d->dns||d->rssi||d->auth);
    return (d->rssi<=127||d->rssi==255)&&(d->auth<=4||d->auth==255)&&
        (n->associated==PF_CONN_UP||(d->rssi==255&&d->auth==255))&&
        (n->ip==PF_CONN_UP?d->ip!=0:!(d->ip||d->gateway||d->mask||d->dns));
}
bool pf_supervisor_init(pf_status_supervisor *s,uint64_t epoch,bool lease){
    if(!s)return false;
    /* Only fresh, zero-initialized objects may acquire a new authority. */
    if(s->phase!=PF_SUP_BLOCKED||s->epoch)return false;
    if(!epoch||!lease)return false;
    *s=(pf_status_supervisor){.phase=PF_SUP_IDLE,.epoch=epoch};
    return true;
}
uint64_t pf_supervisor_attach(pf_status_supervisor *s){
    if(!s||!s->epoch||s->phase==PF_SUP_BLOCKED||s->phase==PF_SUP_QUARANTINED||s->client==UINT64_MAX)return 0;
    if(s->phase==PF_SUP_BUSY)s->phase=PF_SUP_DRAINING;
    s->attached=true;return ++s->client;
}
void pf_supervisor_disconnect(pf_status_supervisor *s,uint64_t client){
    if(!s||!s->attached||!client||client!=s->client)return;
    if(s->phase==PF_SUP_BUSY)s->phase=PF_SUP_DRAINING;
    /* Revoke the generation without freeing ownership. */
    s->attached=false;
}
bool pf_supervisor_begin(pf_status_supervisor *s,uint64_t client,pf_poll_view view,pf_status_token *out){
    if(out)*out=(pf_status_token){0};
    if(!out||!s||s->phase!=PF_SUP_IDLE||!s->attached||!client||client!=s->client||
       !view_valid(view)||s->sequence==UINT64_MAX)return false;
    s->current=(pf_status_token){s->epoch,client,++s->sequence,view};
    s->phase=PF_SUP_BUSY;*out=s->current;return true;
}
bool pf_supervisor_cancel(pf_status_supervisor *s,pf_status_token token){
    if(!s||!same(s->current,token)||(s->phase!=PF_SUP_BUSY&&s->phase!=PF_SUP_DRAINING))return false;
    s->phase=PF_SUP_DRAINING;return true;
}
void pf_supervisor_lease_lost(pf_status_supervisor *s){
    if(s)s->phase=PF_SUP_QUARANTINED;
}
bool pf_supervisor_finish(pf_status_supervisor *s,pf_status_token token,pf_cleanup_evidence cleanup,
                          pf_status_work_outcome outcome,const pf_status_sample *sample,pf_supervisor_reply *out){
    if(out)*out=(pf_supervisor_reply){0};
    if(!s||!same(s->current,token)||(s->phase!=PF_SUP_BUSY&&s->phase!=PF_SUP_DRAINING))return false;
    if(cleanup!=PF_CLEANUP_CONFIRMED){s->phase=PF_SUP_QUARANTINED;return false;}
    bool deliver=s->phase==PF_SUP_BUSY&&s->attached&&token.client==s->client&&out;
    s->current=(pf_status_token){0};s->phase=PF_SUP_IDLE;
    if(!deliver)return false;
    out->token=token;
    out->outcome=outcome==PF_STATUS_WORK_OK&&valid_sample(token.view,sample)?PF_STATUS_WORK_OK:PF_STATUS_WORK_FAILED;
    if(out->outcome==PF_STATUS_WORK_OK)out->sample=*sample;
    return true;
}
bool pf_status_client_bind(pf_status_client *c,uint64_t epoch,uint64_t client){
    if(!c||!epoch||!client||c->epoch||c->client)return false;
    *c=(pf_status_client){.epoch=epoch,.client=client};return true;
}
bool pf_status_client_arm(pf_status_client *c,pf_status_token t,bool clock_ok,uint64_t now){
    if(!c||c->pending||!clock_ok||!token_valid(t)||t.epoch!=c->epoch||t.client!=c->client||
       t.ticket<=c->last_ticket||now<c->last_ms||now>UINT64_MAX-PF_SUPERVISOR_CLIENT_BUDGET_MS)return false;
    c->pending=true;c->token=t;c->last_ticket=t.ticket;c->last_ms=now;
    c->deadline_ms=now+PF_SUPERVISOR_CLIENT_BUDGET_MS;return true;
}
void pf_status_client_cancel(pf_status_client *c){
    if(c){c->pending=false;c->token=(pf_status_token){0};}
}
bool pf_status_client_tick(pf_status_client *c,bool eligible,bool clock_ok,uint64_t now){
    if(!c||!c->pending)return false;
    if(!eligible||!clock_ok||now<c->last_ms||now>=c->deadline_ms){pf_status_client_cancel(c);return false;}
    c->last_ms=now;return true;
}
bool pf_status_client_take(pf_status_client *c,const pf_supervisor_reply *r,bool eligible,bool clock_ok,uint64_t now,pf_supervisor_reply *out){
    if(out)*out=(pf_supervisor_reply){0};
    if(!pf_status_client_tick(c,eligible,clock_ok,now)||!r||!out||!same(c->token,r->token))return false;
    /* Reject malformed or cancelled success; a failure carries no telemetry. */
    bool valid=r->outcome==PF_STATUS_WORK_OK&&valid_sample(r->token.view,&r->sample);
    out->token=r->token;out->outcome=valid?PF_STATUS_WORK_OK:PF_STATUS_WORK_FAILED;
    if(valid)out->sample=r->sample;
    pf_status_client_cancel(c);return true;
}
