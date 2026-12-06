#include "pf_launcher.h"
#include "pf_text.h"
#include "pf_theme.h"
#include "pf_widgets.h"
#include <stdio.h>
#include <string.h>
#define TITLE_CELLS 47u
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const char *const systems[PF_CATALOG_SYSTEM_COUNT]={"ARCADE","ATARI","GAME GEAR","GAME BOY","GAME BOY ADVANCE","GAME BOY COLOR","MEGA DRIVE","NES","NEO GEO POCKET","PC ENGINE","PLAYSTATION","MASTER SYSTEM","SUPER NINTENDO","WONDERSWAN"};
static const char *const screen_names[]={"home","mode","platforms","games","search"};
const char *pf_launcher_screen_name(pf_screen screen){return (unsigned)screen<5u?screen_names[screen]:"unknown";}
const char *pf_launcher_action_name(pf_action action){return pf_action_name(action);}
static void normalize(pf_launcher *s);
static void rebuild_matches(pf_launcher *s);
pf_screen pf_launcher_screen(const pf_launcher *state){
    if(!state||state->selected>3)return PF_SCREEN_HOME;
    pf_launcher s=*state; normalize(&s);
    if(!s.opened)return PF_SCREEN_HOME;
    if(s.selected!=0||!s.catalog)return PF_SCREEN_MODE;
    return s.opened==3?PF_SCREEN_SEARCH:s.opened==2?PF_SCREEN_GAMES:PF_SCREEN_PLATFORMS;
}
static void normalize(pf_launcher *s){
    if(s->opened<0||s->opened>3)s->opened=0;
    if(s->platform>=PF_CATALOG_SYSTEM_COUNT)s->platform=PF_CATALOG_SYSTEM_COUNT-1;
    if(s->query_length>32)s->query_length=32;
    s->query[s->query_length]='\0';
    for(uint32_t i=0;i<s->query_length;i++)if((unsigned char)s->query[i]<32||(unsigned char)s->query[i]>126){s->query[i]=' ';}
    s->search_index=s->search_index>44?44:s->search_index;
    if(s->remembered_col>9)s->remembered_col=9;
    s->hide_other_languages=!!s->hide_other_languages;
    if(s->opened>=2&&(s->selected!=0||!s->catalog))s->opened=0;
    if(s->opened==2&&!s->counts[s->platform])s->opened=1;
    if(s->match_count>s->counts[s->platform])s->match_count=s->counts[s->platform];
    if(s->match_count>s->match_capacity)s->match_count=s->match_capacity;
    if(s->opened==2){uint32_t limit=s->matches&&s->match_capacity>=s->counts[s->platform]?s->match_count:s->counts[s->platform];if(s->game_index>limit)s->game_index=limit;}
}
static void index_catalog(pf_launcher *s){
    if(s->indexed)return;
    memset(s->first,0,sizeof s->first);memset(s->counts,0,sizeof s->counts);
    for(uint32_t i=0;i<s->catalog->count;i++){pf_game g;if(!pf_catalog_get(s->catalog,i,&g))continue;if(!s->counts[g.system])s->first[g.system]=i;s->counts[g.system]++;}
    s->indexed=1;rebuild_matches(s);
}
static int buffer_ok(const pf_launcher *s){return s->matches&&s->match_capacity>=s->counts[s->platform];}
static int title_matches(pf_launcher *s,uint32_t record,pf_game *game){
    char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(s->catalog,record,game))return s->query_length==0;
    if(game->system!=s->platform)return 0;
    if(!s->query_length){
        if(!pf_catalog_string(s->catalog,game->title,title,sizeof title))return 1;
        return !s->hide_other_languages||game->rank!=PF_RANK_OTHER_LANGUAGE;
    }
    if(s->hide_other_languages&&game->rank==PF_RANK_OTHER_LANGUAGE)return 0;
    if(!pf_catalog_string(s->catalog,game->title,title,sizeof title))return 0;
    size_t n=strlen(title), q=s->query_length;
    for(size_t i=0;i+q<=n;i++){size_t j=0;for(;j<q;j++){unsigned char a=(unsigned char)title[i+j],b=(unsigned char)s->query[j];if(a<128&&b<128){if(a>='a'&&a<='z')a=(unsigned char)(a-'a'+'A');if(b>='a'&&b<='z')b=(unsigned char)(b-'a'+'A');}if(a!=b)break;}if(j==q)return 1;}
    return 0;
}
static void rebuild_matches(pf_launcher *s){
    if(!s->catalog||!s->indexed){s->match_count=0;return;}
    uint32_t n=s->counts[s->platform];
    if(!buffer_ok(s)){s->match_count=0;return;}
    uint32_t out=0;
    for(uint32_t i=0;i<n;i++){pf_game g;if(title_matches(s,s->first[s->platform]+i,&g))s->matches[out++]=s->first[s->platform]+i;}
    s->match_count=out;
}
static int key_row(uint32_t idx){return idx<40?(int)(idx/10):idx<44?4:5;}
static void move_search(pf_launcher *s,pf_action a){
    uint32_t i=s->search_index;int row=key_row(i),col=(int)(i%10);
    static const uint32_t action_for_col[]={40,40,40,41,41,42,42,43,43,43};
    if(row==5){if(a==PF_UP)s->search_index=action_for_col[s->remembered_col];return;}
    if(row<4){if(a==PF_UP){if(row>0)s->search_index=(uint32_t)(row-1)*10+(uint32_t)col;}
        else if(a==PF_DOWN){if(row<3)s->search_index=(uint32_t)(row+1)*10+(uint32_t)col;else{s->remembered_col=(unsigned)col;s->search_index=action_for_col[col];}}
        else if(a==PF_LEFT&&col>0)s->search_index=i-1;
        else if(a==PF_RIGHT&&col<9)s->search_index=i+1;
    }else if(row==4){if(a==PF_LEFT&&i>40)s->search_index=i-1;else if(a==PF_RIGHT&&i<43)s->search_index=i+1;else if(a==PF_DOWN)s->search_index=44;else if(a==PF_UP)s->search_index=30u+s->remembered_col;}
}
void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s||s->selected>3)return;
    normalize(s);
    if(s->opened){
        if(s->selected!=0||!s->catalog){if(a==PF_BACK)s->opened=0;return;}index_catalog(s);
        if(s->opened==1){uint32_t p=s->platform;if(a==PF_BACK)s->opened=0;if(pf_list_move(&p,PF_CATALOG_SYSTEM_COUNT,a))s->platform=(unsigned)p;if(a==PF_ACCEPT&&s->counts[s->platform]){s->opened=2;s->game_index=1;s->query[0]='\0';s->query_length=0;s->hide_other_languages=0;s->search_index=0;rebuild_matches(s);}}
        else if(s->opened==2){
            uint32_t total=buffer_ok(s)?s->match_count:s->counts[s->platform];
            if(a==PF_BACK){s->opened=1;s->query[0]='\0';s->query_length=0;s->hide_other_languages=0;s->search_index=0;s->remembered_col=0;s->game_index=0;rebuild_matches(s);return;}
            if(a==PF_UP){if(s->game_index)s->game_index--;}
            else if(a==PF_DOWN){if(s->game_index<total)s->game_index++;}
            else if(a==PF_LEFT){if(s->game_index>1)s->game_index=s->game_index>PF_LAUNCHER_PAGE_ROWS?s->game_index-PF_LAUNCHER_PAGE_ROWS:1;}
            else if(a==PF_RIGHT&&s->game_index<total){uint32_t remain=total-s->game_index;s->game_index+=remain>PF_LAUNCHER_PAGE_ROWS?PF_LAUNCHER_PAGE_ROWS:remain;}
            else if(a==PF_ACCEPT&&s->game_index==0&&buffer_ok(s)){rebuild_matches(s);s->opened=3;s->search_index=0;s->remembered_col=0;}
        }else{
            if(a==PF_BACK){s->opened=2;s->game_index=s->match_count?1:0;return;}
            if(a==PF_UP||a==PF_DOWN||a==PF_LEFT||a==PF_RIGHT){move_search(s,a);return;}
            if(a==PF_ACCEPT){uint32_t i=s->search_index;
                if(i<40){static const char keys[40]="ABCDEFGHIJ""KLMNOPQRST""UVWXYZ0123""456789.-'&";if(s->query_length<32)s->query[s->query_length++]=keys[i];}
                else if(i==40){if(s->query_length<32&&s->query_length>0&&s->query[s->query_length-1]!=' ')s->query[s->query_length++]=' ';}
                else if(i==41){if(s->query_length)s->query_length--;}
                else if(i==42){s->query_length=0;}
                else if(i==43){s->opened=2;s->game_index=s->match_count?1:0;rebuild_matches(s);return;}
                else {s->hide_other_languages=!s->hide_other_languages;}
                s->query[s->query_length]='\0';rebuild_matches(s);
            }
        }return;
    }
    switch(a){case PF_UP:if(s->selected>=2)s->selected-=2;break;case PF_DOWN:if(s->selected<2)s->selected+=2;break;case PF_LEFT:if(s->selected%2)s->selected--;break;case PF_RIGHT:if(!(s->selected%2))s->selected++;break;case PF_ACCEPT:s->opened=1;if(s->selected==0&&s->catalog)index_catalog(s);break;case PF_BACK:break;}
}
static void icon(pf_surface *s,int x,int y,unsigned i,uint32_t c){pf_round_rect(s,x,y,60,60,12,PF_COLOR_ICON);if(i==0){pf_round_rect(s,x+9,y+16,42,29,10,c);pf_round_rect(s,x+12,y+19,36,23,7,PF_COLOR_ICON);pf_rect(s,x+17,y+29,13,3,c);pf_rect(s,x+22,y+24,3,13,c);pf_rect(s,x+36,y+25,4,4,c);pf_rect(s,x+41,y+34,4,4,c);}else if(i==1){for(int j=0;j<4;j++)pf_round_rect(s,x+12+j%2*20,y+12+j/2*20,16,16,3,c);}else if(i==2){pf_round_rect(s,x+9,y+13,42,34,5,c);pf_round_rect(s,x+12,y+16,36,28,3,PF_COLOR_ICON);for(int j=0;j<8;j++){pf_rect(s,x+18+j,y+22+j,3,3,c);pf_rect(s,x+18+j,y+36-j,3,3,c);}pf_rect(s,x+31,y+36,11,3,c);}else{pf_rect(s,x+28,y+12,4,36,c);pf_rect(s,x+12,y+28,36,4,c);pf_round_rect(s,x+23,y+23,14,14,7,c);pf_round_rect(s,x+8,y+25,10,10,5,c);pf_round_rect(s,x+42,y+25,10,10,5,c);pf_round_rect(s,x+25,y+8,10,10,5,c);pf_round_rect(s,x+25,y+42,10,10,5,c);}}
static void platform_icon(pf_surface *s,unsigned i,int y,uint32_t accent){if(i==0){pf_rect(s,35,y+7,16,24,accent);pf_rect(s,38,y+10,10,9,PF_COLOR_SURFACE);pf_rect(s,38,y+23,4,3,PF_COLOR_SURFACE);}else if(i==10){pf_round_rect(s,34,y+9,20,20,10,accent);pf_round_rect(s,41,y+16,6,6,3,PF_COLOR_SURFACE);}else if(i==2||i==3||i==4||i==5||i==8||i==13){pf_round_rect(s,35,y+7,17,24,3,accent);pf_rect(s,38,y+10,11,9,PF_COLOR_SURFACE);pf_rect(s,38,y+23,5,2,PF_COLOR_SURFACE);pf_rect(s,46,y+23,3,3,PF_COLOR_SURFACE);}else{pf_round_rect(s,33,y+12,23,15,5,accent);pf_rect(s,37,y+18,7,2,PF_COLOR_SURFACE);pf_rect(s,39,y+15,2,8,PF_COLOR_SURFACE);pf_rect(s,48,y+17,3,3,PF_COLOR_SURFACE);}}
static void rom_count(char *out,size_t size,uint32_t n){snprintf(out,size,"%lu %s",(unsigned long)n,n==1?"ROM":"ROMS");}
static void pf_footer_launcher(pf_surface *s,const char *label,int enabled,const char *reason){pf_footer(s,label,enabled,PF_COLOR_GAMING,reason);}
static void draw_platforms(pf_surface *s,const pf_launcher *st){char info[64];snprintf(info,sizeof info,"PLATFORMS   ");rom_count(info+strlen(info),sizeof info-strlen(info),st->catalog->count);pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,info,3,PF_COLOR_GAMING);unsigned start=pf_list_page_start(st->platform);for(unsigned i=start;i<start+PF_LIST_PAGE_ROWS&&i<PF_CATALOG_SYSTEM_COUNT;i++){int y=pf_list_row(s,i-start,i==st->platform);platform_icon(s,i,y,i==st->platform?PF_COLOR_GAMING:PF_COLOR_MUTED);pf_text_draw(s,65,y+10,systems[i],2,PF_COLOR_TEXT);rom_count(info,sizeof info,st->counts[i]);pf_text_draw_right(s,604,y+10,info,2,PF_COLOR_MUTED);}pf_list_hint(s,st->platform,st->catalog->count?PF_CATALOG_SYSTEM_COUNT:0,"EMPTY CATALOG");if(st->counts[st->platform])pf_footer_launcher(s,"SELECT",1,NULL);else pf_footer_launcher(s,"SELECT",0,"NO GAMES ON THIS PLATFORM");}
static uint32_t visible_count(const pf_launcher *st){return buffer_ok(st)?st->match_count:st->counts[st->platform];}
static void draw_games(pf_surface *s,const pf_launcher *st){char title[PF_CATALOG_MAX_STRING+1],info[64];uint32_t n=visible_count(st),all=st->counts[st->platform];pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,systems[st->platform],3,PF_COLOR_GAMING);if(st->query_length||st->hide_other_languages)snprintf(info,sizeof info,"%lu OF %lu ROMS",(unsigned long)n,(unsigned long)all);else rom_count(info,sizeof info,n);pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);uint32_t start=pf_list_page_start(st->game_index);for(uint32_t slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<=n;slot++){uint32_t i=start+slot;int y=pf_list_row(s,slot,i==st->game_index);if(i==0){pf_round_rect(s,38,y+12,14,12,6,i==st->game_index?PF_COLOR_GAMING:PF_COLOR_MUTED);pf_rect(s,50,y+23,7,3,i==st->game_index?PF_COLOR_GAMING:PF_COLOR_MUTED);pf_text_draw(s,65,y+10,"SEARCH AND FILTER",2,PF_COLOR_TEXT);char summary[64];if(!st->query_length&&!st->hide_other_languages)snprintf(summary,sizeof summary,"ALL TITLES");else if(st->query_length&&st->hide_other_languages)snprintf(summary,sizeof summary,"\"%s\"  NO OTHER LANG",st->query);else if(st->query_length)snprintf(summary,sizeof summary,"\"%s\"",st->query);else snprintf(summary,sizeof summary,"NO OTHER LANG");pf_text_draw_fit(s,350,y+10,summary,2,PF_COLOR_MUTED,21);continue;}uint32_t rec=buffer_ok(st)?st->matches[i-1]:st->first[st->platform]+i-1;pf_game g;int ok=pf_catalog_get(st->catalog,rec,&g)&&g.system==st->platform&&pf_catalog_string(st->catalog,g.title,title,sizeof title);pf_text_draw_fit(s,34,y+5,ok?title:"UNREADABLE ENTRY",2,ok?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);pf_text_draw(s,34,y+23,systems[st->platform],1,PF_COLOR_MUTED);}if(n)pf_list_hint(s,st->game_index,n+1,"NO MATCHING TITLES");else{pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"LEFT RIGHT PAGE   B BACK",1,PF_COLOR_MUTED);pf_text_draw_right(s,616,PF_LIST_HINT_Y,"NO MATCHING TITLES",1,PF_COLOR_MUTED);}if(st->game_index==0){if(!buffer_ok(st))pf_footer_launcher(s,"SEARCH",0,"SEARCH NEEDS A MATCH BUFFER");else pf_footer_launcher(s,"SEARCH",1,NULL);}else if(!n)pf_footer_launcher(s,"PLAY",0,"NO MATCHING TITLES");else pf_footer_launcher(s,"PLAY",0,"PLAY NEEDS AN EMULATOR ADAPTER");}
static void draw_search(pf_surface *s,const pf_launcher *st){char title[128],count[48];snprintf(title,sizeof title,"SEARCH %s",systems[st->platform]);pf_text_draw_fit(s,PF_MARGIN,PF_LIST_TITLE_Y,title,3,PF_COLOR_GAMING,43);snprintf(count,sizeof count,"%lu MATCH%s",(unsigned long)st->match_count,st->match_count==1?"":"ES");pf_text_draw_right(s,604,88,count,2,PF_COLOR_MUTED);pf_round_rect(s,PF_MARGIN,PF_LIST_Y,PF_CONTENT_W,PF_LIST_ROW_H,5,PF_COLOR_BORDER);pf_round_rect(s,PF_MARGIN+1,PF_LIST_Y+1,PF_CONTENT_W-2,PF_LIST_ROW_H-2,4,PF_COLOR_SURFACE);if(st->query_length)pf_text_draw(s,34,PF_LIST_Y+10,st->query,2,PF_COLOR_TEXT);else pf_text_draw(s,34,PF_LIST_Y+10,"TYPE TO FILTER TITLES",2,PF_COLOR_MUTED);int cx=34+(st->query_length?(int)st->query_length*12:(int)pf_text_cells("TYPE TO FILTER TITLES")*12);pf_rect(s,cx,PF_LIST_Y+9,8,18,PF_COLOR_GAMING);
    static const char keys[40]="ABCDEFGHIJ""KLMNOPQRST""UVWXYZ0123""456789.-'&";for(unsigned i=0;i<40;i++){unsigned row=i/10,col=i%10;int x=27+(int)col*59,y=pf_list_row_y(row+1);int focused=st->search_index==i;pf_round_rect(s,x,y,55,38,5,focused?PF_COLOR_GAMING:PF_COLOR_BORDER);pf_round_rect(s,x+(focused?2:1),y+(focused?2:1),55-(focused?4:2),38-(focused?4:2),4,focused?PF_COLOR_FOCUS:PF_COLOR_SURFACE);char k[2]={keys[i],0};int tx=x+(55-(int)pf_text_cells(k)*12)/2;pf_text_draw(s,tx,y+10,k,2,PF_COLOR_TEXT);}
    static const char *acts[]={"SPACE","DELETE","CLEAR","DONE"};static const unsigned ax[]={0,3,5,7},aw[]={3,2,2,3};for(unsigned a=0;a<4;a++){int x=27+(int)ax[a]*59,w=(int)aw[a]*59-4,y=pf_list_row_y(5);int focused=st->search_index==40+a;pf_round_rect(s,x,y,w,38,5,focused?PF_COLOR_GAMING:PF_COLOR_BORDER);pf_round_rect(s,x+(focused?2:1),y+(focused?2:1),w-(focused?4:2),38-(focused?4:2),4,focused?PF_COLOR_FOCUS:PF_COLOR_SURFACE);int text_cells=(int)pf_text_cells(acts[a]);int fit_cells=w/12-1;if(text_cells>fit_cells)text_cells=fit_cells;int tx=x+(w-text_cells*12)/2;pf_text_draw_fit(s,tx,y+10,acts[a],2,PF_COLOR_TEXT,(unsigned)(w/12-1));}
    int ly=pf_list_row(s,6,st->search_index==44);pf_text_draw(s,34,ly+10,"LANGUAGE",2,st->search_index==44?PF_COLOR_TEXT:PF_COLOR_MUTED);pf_text_draw_right(s,604,ly+10,st->hide_other_languages?"HIDE OTHER LANGUAGES":"ALL",2,st->search_index==44?PF_COLOR_TEXT:PF_COLOR_MUTED);pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"A TYPE  B KEEP AND RETURN",1,PF_COLOR_MUTED);const char *label=st->search_index<40?"TYPE":"SELECT";int can=st->query_length<32||st->search_index>=40;if(st->search_index==40&&(st->query_length==0||st->query[st->query_length-1]==' '))can=0;if(st->search_index>=41)can=1;pf_footer_launcher(s,label,can,can?NULL:"SEARCH IS LIMITED TO 32 CHARACTERS");}
void pf_launcher_draw(pf_surface *s,const pf_launcher *state){if(!state||state->selected>3)return;pf_launcher st=*state;normalize(&st);pf_clear(s,PF_COLOR_BG);pf_header(s,"DESKTOP");switch(pf_launcher_screen(&st)){case PF_SCREEN_PLATFORMS:draw_platforms(s,&st);break;case PF_SCREEN_GAMES:draw_games(s,&st);break;case PF_SCREEN_SEARCH:draw_search(s,&st);break;case PF_SCREEN_MODE:pf_text_draw(s,24,120,names[st.selected],4,pf_mode_accent(st.selected));pf_text_draw(s,24,190,st.selected==0?"NO CATALOG LOADED":"BACKEND NOT CONNECTED",2,PF_COLOR_TEXT);pf_text_draw(s,24,230,"PRESS B TO RETURN",2,PF_COLOR_MUTED);pf_footer_launcher(s,"SELECT",0,"NOTHING TO SELECT");break;case PF_SCREEN_HOME:for(unsigned i=0;i<4;i++){int x=24+(i%2)*306,y=80+(i/2)*173;pf_round_rect(s,x,y,286,154,13,i==st.selected?pf_mode_accent(i):PF_COLOR_BORDER);pf_round_rect(s,x+2,y+2,282,150,11,i==st.selected?PF_COLOR_FOCUS:PF_COLOR_SURFACE);icon(s,x+18,y+15,i,pf_mode_accent(i));pf_text_draw(s,x+18,y+90,names[i],3,PF_COLOR_TEXT);pf_text_draw(s,x+18,y+120,desc[i],2,PF_COLOR_MUTED);}pf_footer_launcher(s,"SELECT",1,NULL);break;}}
