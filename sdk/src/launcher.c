#include "pf_launcher.h"
#include "pf_text.h"
#include "pf_theme.h"
#include "pf_widgets.h"
#include <stdio.h>
#include <string.h>
/* Launcher screens composed from the shared SDK (pf_text, pf_widgets, pf_theme).
 * Only launcher-specific content lives here: mode cards, mode and platform icons,
 * platform names and the screen state machine. */
#define TITLE_CELLS 47u /* scale-2 cells that fit a list row between x=34 and x=604 */
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const char *const systems[PF_CATALOG_SYSTEM_COUNT]={"ARCADE","ATARI","GAME GEAR","GAME BOY","GAME BOY ADVANCE","GAME BOY COLOR","MEGA DRIVE","NES","NEO GEO POCKET","PC ENGINE","PLAYSTATION","MASTER SYSTEM","SUPER NINTENDO","WONDERSWAN"};
static const char *const screen_names[]={"home","mode","platforms","games"};
const char *pf_launcher_screen_name(pf_screen screen){
    return (unsigned)screen<4u?screen_names[screen]:"unknown";
}
const char *pf_launcher_action_name(pf_action action){
    return pf_action_name(action);
}
static void normalize(pf_launcher *s);
pf_screen pf_launcher_screen(const pf_launcher *state){
    if(!state||state->selected>3)return PF_SCREEN_HOME;
    pf_launcher s=*state;
    normalize(&s);
    if(!s.opened)return PF_SCREEN_HOME;
    if(s.selected!=0||!s.catalog)return PF_SCREEN_MODE;
    return s.opened==2?PF_SCREEN_GAMES:PF_SCREEN_PLATFORMS;
}
/* Brings any field combination back into range so input and drawing never index
 * past the platform tables or a platform's game range. */
static void normalize(pf_launcher *s){
    if(s->opened<0||s->opened>2)s->opened=0;
    if(s->platform>=PF_CATALOG_SYSTEM_COUNT)s->platform=PF_CATALOG_SYSTEM_COUNT-1;
    if(s->opened==2&&(s->selected!=0||!s->catalog||!s->counts[s->platform]))s->opened=1;
    if(s->opened==2&&s->game_index>=s->counts[s->platform])s->game_index=s->counts[s->platform]-1;
}
static void index_catalog(pf_launcher *s){
    if(s->indexed)return;
    memset(s->first,0,sizeof s->first);
    memset(s->counts,0,sizeof s->counts);
    for(uint32_t i=0;i<s->catalog->count;i++){
        pf_game g;
        if(!pf_catalog_get(s->catalog,i,&g))continue;
        if(!s->counts[g.system])s->first[g.system]=i;
        s->counts[g.system]++;
    }
    s->indexed=1;
}
void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s || s->selected>3) return;
    normalize(s);
    if(s->opened){
        if(s->selected!=0||!s->catalog){if(a==PF_BACK)s->opened=0;return;}
        index_catalog(s);
        normalize(s);
        if(s->opened==1){
            uint32_t platform=s->platform;
            if(a==PF_BACK)s->opened=0;
            if(pf_list_move(&platform,PF_CATALOG_SYSTEM_COUNT,a))s->platform=(unsigned)platform;
            if(a==PF_ACCEPT&&s->counts[s->platform]){s->opened=2;s->game_index=0;}
        }else{
            if(a==PF_BACK)s->opened=1;
            pf_list_move(&s->game_index,s->counts[s->platform],a);
        }
        return;
    }
    switch(a){
    case PF_UP: if(s->selected>=2)s->selected-=2;break;
    case PF_DOWN: if(s->selected<2)s->selected+=2;break;
    case PF_LEFT: if(s->selected%2)s->selected--;break;
    case PF_RIGHT: if(!(s->selected%2))s->selected++;break;
    case PF_ACCEPT:s->opened=1;if(s->selected==0&&s->catalog)index_catalog(s);break;
    case PF_BACK:break;
    }
}
static void icon(pf_surface *s,int x,int y,unsigned i,uint32_t c){
    pf_round_rect(s,x,y,60,60,12,PF_COLOR_ICON);
    if(i==0){
        pf_round_rect(s,x+9,y+16,42,29,10,c);
        pf_round_rect(s,x+12,y+19,36,23,7,PF_COLOR_ICON);
        pf_rect(s,x+17,y+29,13,3,c);pf_rect(s,x+22,y+24,3,13,c);
        pf_rect(s,x+36,y+25,4,4,c);pf_rect(s,x+41,y+34,4,4,c);
    }else if(i==1){
        for(int j=0;j<4;j++) pf_round_rect(s,x+12+j%2*20,y+12+j/2*20,16,16,3,c);
    }else if(i==2){
        pf_round_rect(s,x+9,y+13,42,34,5,c);pf_round_rect(s,x+12,y+16,36,28,3,PF_COLOR_ICON);
        for(int j=0;j<8;j++){pf_rect(s,x+18+j,y+22+j,3,3,c);pf_rect(s,x+18+j,y+36-j,3,3,c);}
        pf_rect(s,x+31,y+36,11,3,c);
    }else{
        pf_rect(s,x+28,y+12,4,36,c);pf_rect(s,x+12,y+28,36,4,c);
        pf_round_rect(s,x+23,y+23,14,14,7,c);
        pf_round_rect(s,x+8,y+25,10,10,5,c);pf_round_rect(s,x+42,y+25,10,10,5,c);
        pf_round_rect(s,x+25,y+8,10,10,5,c);pf_round_rect(s,x+25,y+42,10,10,5,c);
    }
}
static void platform_icon(pf_surface *s,unsigned i,int y,uint32_t accent){
    if(i==0){
        pf_rect(s,35,y+7,16,24,accent);
        pf_rect(s,38,y+10,10,9,PF_COLOR_SURFACE);
        pf_rect(s,38,y+23,4,3,PF_COLOR_SURFACE);
    }else if(i==10){
        pf_round_rect(s,34,y+9,20,20,10,accent);
        pf_round_rect(s,41,y+16,6,6,3,PF_COLOR_SURFACE);
    }else if(i==2||i==3||i==4||i==5||i==8||i==13){
        pf_round_rect(s,35,y+7,17,24,3,accent);
        pf_rect(s,38,y+10,11,9,PF_COLOR_SURFACE);
        pf_rect(s,38,y+23,5,2,PF_COLOR_SURFACE);
        pf_rect(s,46,y+23,3,3,PF_COLOR_SURFACE);
    }else{
        pf_round_rect(s,33,y+12,23,15,5,accent);
        pf_rect(s,37,y+18,7,2,PF_COLOR_SURFACE);
        pf_rect(s,39,y+15,2,8,PF_COLOR_SURFACE);
        pf_rect(s,48,y+17,3,3,PF_COLOR_SURFACE);
    }
}
static void rom_count(char *out,size_t size,uint32_t n){
    snprintf(out,size,"%lu %s",(unsigned long)n,n==1?"ROM":"ROMS");
}
/* Launcher footers use the brand accent for an enabled A. */
static void pf_footer_launcher(pf_surface *s,const char *a_label,int a_enabled,const char *reason){
    pf_footer(s,a_label,a_enabled,PF_COLOR_GAMING,reason);
}
static void draw_platforms(pf_surface *s,const pf_launcher *st){
    char info[64];
    snprintf(info,sizeof info,"PLATFORMS   ");
    rom_count(info+strlen(info),sizeof info-strlen(info),st->catalog->count);
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,info,3,PF_COLOR_GAMING);
    unsigned start=pf_list_page_start(st->platform);
    for(unsigned i=start;i<start+PF_LIST_PAGE_ROWS&&i<PF_CATALOG_SYSTEM_COUNT;i++){
        int y=pf_list_row(s,i-start,i==st->platform);
        platform_icon(s,i,y,i==st->platform?PF_COLOR_GAMING:PF_COLOR_MUTED);
        pf_text_draw(s,65,y+10,systems[i],2,PF_COLOR_TEXT);
        rom_count(info,sizeof info,st->counts[i]);
        pf_text_draw_right(s,604,y+10,info,2,PF_COLOR_MUTED);
    }
    pf_list_hint(s,st->platform,st->catalog->count?PF_CATALOG_SYSTEM_COUNT:0,"EMPTY CATALOG");
    if(st->counts[st->platform])pf_footer_launcher(s,"SELECT",1,NULL);
    else pf_footer_launcher(s,"SELECT",0,"NO GAMES ON THIS PLATFORM");
}
static void draw_games(pf_surface *s,const pf_launcher *st){
    char title[PF_CATALOG_MAX_STRING+1], info[32];
    pf_catalog *c=st->catalog;
    uint32_t n=st->counts[st->platform];
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,systems[st->platform],3,PF_COLOR_GAMING);
    rom_count(info,sizeof info,n);
    pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);
    uint32_t start=pf_list_page_start(st->game_index);
    for(uint32_t i=start;i<n&&i-start<PF_LIST_PAGE_ROWS;i++){
        pf_game g;
        int y=pf_list_row(s,i-start,i==st->game_index), ok;
        ok=pf_catalog_get(c,st->first[st->platform]+i,&g)&&g.system==st->platform
           &&pf_catalog_string(c,g.title,title,sizeof title);
        pf_text_draw_fit(s,34,y+5,ok?title:"UNREADABLE ENTRY",2,ok?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);
        pf_text_draw(s,34,y+23,systems[st->platform],1,PF_COLOR_MUTED);
    }
    pf_list_hint(s,st->game_index,n,"EMPTY CATALOG");
    pf_footer_launcher(s,"PLAY",0,"PLAY NEEDS AN EMULATOR ADAPTER");
}
void pf_launcher_draw(pf_surface *s,const pf_launcher *state){
    if(!state||state->selected>3)return;
    pf_launcher st=*state;
    normalize(&st);
    pf_clear(s,PF_COLOR_BG);
    pf_header(s,"DESKTOP");
    switch(pf_launcher_screen(&st)){
    case PF_SCREEN_PLATFORMS: draw_platforms(s,&st);break;
    case PF_SCREEN_GAMES: draw_games(s,&st);break;
    case PF_SCREEN_MODE:
        pf_text_draw(s,24,120,names[st.selected],4,pf_mode_accent(st.selected));
        pf_text_draw(s,24,190,st.selected==0?"NO CATALOG LOADED":"BACKEND NOT CONNECTED",2,PF_COLOR_TEXT);
        pf_text_draw(s,24,230,"PRESS B TO RETURN",2,PF_COLOR_MUTED);
        pf_footer_launcher(s,"SELECT",0,"NOTHING TO SELECT");
        break;
    case PF_SCREEN_HOME:
        for(unsigned i=0;i<4;i++){
            int x=24+(i%2)*306,y=80+(i/2)*173;
            pf_round_rect(s,x,y,286,154,13,i==st.selected?pf_mode_accent(i):PF_COLOR_BORDER);
            pf_round_rect(s,x+2,y+2,282,150,11,i==st.selected?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
            icon(s,x+18,y+15,i,pf_mode_accent(i));
            pf_text_draw(s,x+18,y+90,names[i],3,PF_COLOR_TEXT);
            pf_text_draw(s,x+18,y+120,desc[i],2,PF_COLOR_MUTED);
        }
        pf_footer_launcher(s,"SELECT",1,NULL);
        break;
    }
}
