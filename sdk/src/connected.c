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

static const char *sections[]={"WI-FI NETWORKS","TAILSCALE","REMOTE SERVICES","SECURITY","DIAGNOSTICS"};
void pf_connected_menu_input(pf_connected_menu *m,pf_action a){
    if(m->page>5)m->page=0;
    if(m->focus>4)m->focus=0;
    if(m->page){if(a==PF_BACK)m->page=0;return;}
    if(a==PF_UP&&m->focus)m->focus--;
    if(a==PF_DOWN&&m->focus<4)m->focus++;
    if(a==PF_ACCEPT)m->page=m->focus+1;
}
void pf_connected_menu_draw(pf_surface *s,const pf_connected_menu *m,const pf_connected *state){
    if(m->page==5){pf_connected_draw(s,state);return;}
    pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
    if(m->page>=1&&m->page<=4){
        pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,sections[m->page-1],3,PF_COLOR_CONNECTED);
        pf_text_draw(s,PF_MARGIN,PF_LIST_Y,"CONFIGURATION ADAPTER REQUIRED",2,PF_COLOR_MUTED);
        pf_footer(s,"SELECT",0,PF_COLOR_CONNECTED,"NOT CONNECTED");
        return;
    }
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"SETTINGS",3,PF_COLOR_CONNECTED);
    for(unsigned i=0;i<5;i++){
        int y=pf_list_row(s,i,i==m->focus);
        pf_text_draw(s,PF_MARGIN+12,y+12,sections[i],2,PF_COLOR_TEXT);
    }
    pf_footer(s,"SELECT",1,PF_COLOR_CONNECTED,0);
}
