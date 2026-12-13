#include "status_session.h"

int pf_status_session_step_admitted(pf_status_session *s,pf_poll_view view,int admitted,uint64_t now,
                                    int toggle,int busy,int failed){
    int eligible=admitted==1&&view>=PF_POLL_WIFI&&view<=PF_POLL_DETAILS;
    if(s->active){
        if(toggle||failed||!eligible||view!=s->view||now<s->last_ms||
           now-s->last_ms>PF_SESSION_GAP_MS||pf_status_session_expired(s->started_ms,now)){
            *s=(pf_status_session){0};return 0;
        }
        s->last_ms=now;return 1;
    }
    if(!toggle||busy||failed||!eligible)return 0;
    *s=(pf_status_session){1,view,now,now};return 1;
}
int pf_status_session_step(pf_status_session *s,pf_poll_view view,pf_status_lifecycle sig,
                           int toggle,int busy,int failed){
    return pf_status_session_step_admitted(s,view,sig.verified==1&&sig.awake==1&&sig.board_present==1,
                                           sig.now_ms,toggle,busy,failed);
}
