#include "pf_connected.h"
#include "pf_widgets.h"
#include "pf_text.h"
static const char *label(pf_conn_state state){
    switch(state){case PF_CONN_UP:return "AVAILABLE";case PF_CONN_DOWN:return "UNAVAILABLE";default:return "UNKNOWN";}
}
void pf_connected_draw(pf_surface *s,const pf_connected *state){
    if(!s)return;
    const pf_connected empty={0};
    if(!state)state=&empty;
    const char *names[]={"ESP32 GATEWAY","TAILNET","TCP ENDPOINT","HERMES"};
    const pf_conn_state values[]={state->gateway,state->tailnet,state->endpoint,state->service};
    pf_clear(s,PF_COLOR_BG);
    pf_header(s,"CONNECTED");
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"NETWORK DIAGNOSTICS",3,PF_COLOR_CONNECTED);
    for(unsigned i=0;i<4;i++){
        int y=pf_list_row(s,i,0);
        pf_text_draw(s,PF_MARGIN+12,y+12,names[i],2,PF_COLOR_TEXT);
        pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN-12,y+12,label(values[i]),2,
            values[i]==PF_CONN_UP?PF_COLOR_CONNECTED:PF_COLOR_MUTED);
    }
    pf_footer(s,"REFRESH",0,PF_COLOR_CONNECTED,"ADAPTER REQUIRED");
}
