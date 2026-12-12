#include "status_session.h"

int pf_status_session_step(pf_status_session *s,pf_poll_view view,pf_status_lifecycle sig,
                           int toggle,int busy,int failed){
    int eligible=sig.verified==1&&sig.awake==1&&sig.board_present==1&&
        view>=PF_POLL_WIFI&&view<=PF_POLL_DETAILS;
    if(s->active){
        if(toggle||failed||!eligible||view!=s->view||sig.now_ms<s->last_ms||
           sig.now_ms-s->last_ms>PF_SESSION_GAP_MS||
           sig.now_ms-s->started_ms>=PF_SESSION_LIMIT_MS){
            *s=(pf_status_session){0};return 0;
        }
        s->last_ms=sig.now_ms;return 1;
    }
    if(!toggle||busy||failed||!eligible)return 0;
    *s=(pf_status_session){1,view,sig.now_ms,sig.now_ms};return 1;
}
