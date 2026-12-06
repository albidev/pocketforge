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
static const char *const screen_names[]={"home","mode","platforms","games","search"};
const char *pf_launcher_screen_name(pf_screen screen){
    return (unsigned)screen<5u?screen_names[screen]:"unknown";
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
    if(s.opened==3){
        return PF_SCREEN_SEARCH;
    }
    if(s.opened==2){
        return PF_SCREEN_GAMES;
    }
    return PF_SCREEN_PLATFORMS;
}
/* Brings any field combination back into range so input and drawing never index
 * past the platform tables or a platform's game range. */
static void normalize(pf_launcher *s){
    if(s->opened<0||s->opened>3){
        s->opened=0;
    }
    if(s->platform>=PF_CATALOG_SYSTEM_COUNT){
        s->platform=PF_CATALOG_SYSTEM_COUNT-1;
    }
    if(s->query_length>PF_LAUNCHER_QUERY_MAX){
        s->query_length=PF_LAUNCHER_QUERY_MAX;
    }
    s->query[s->query_length]='\0';
    for(uint32_t i=0;i<s->query_length;i++){
        unsigned char ch=(unsigned char)s->query[i];
        if(ch<32||ch>126){
            s->query[i]=' ';
        }
    }
    if(s->search_index>44){
        s->search_index=44;
    }
    if(s->remembered_col>9){
        s->remembered_col=9;
    }
    s->hide_other_languages=!!s->hide_other_languages;
    if(s->opened>=2
       &&(s->selected!=0||!s->catalog||!s->counts[s->platform])){
        s->opened=1;
    }
    if(s->match_count>s->counts[s->platform]){
        s->match_count=s->counts[s->platform];
    }
    if(s->match_count>s->match_capacity){
        s->match_count=s->match_capacity;
    }
    if(s->opened==2){
        uint32_t limit=s->counts[s->platform];
        if(s->matches&&s->match_capacity>=limit){
            limit=s->match_count;
        }
        if(s->game_index>limit){
            s->game_index=limit;
        }
    }
}
static void rebuild_matches(pf_launcher *s);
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
    rebuild_matches(s);
}
#define PF_SEARCH_KEY_COUNT 40u
#define PF_SEARCH_SPACE 40u
#define PF_SEARCH_DELETE 41u
#define PF_SEARCH_CLEAR 42u
#define PF_SEARCH_DONE 43u
#define PF_SEARCH_LANGUAGE 44u

static int match_buffer_available(const pf_launcher *s){
    return s->matches&&s->match_capacity>=s->counts[s->platform];
}

static unsigned char ascii_upper(unsigned char ch){
    if(ch>='a'&&ch<='z'){
        return (unsigned char)(ch-'a'+'A');
    }
    return ch;
}

/* Match ASCII case-insensitively without folding UTF-8 bytes. */
static int title_matches(pf_launcher *s,uint32_t record,pf_game *game){
    char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(s->catalog,record,game)){
        return s->query_length==0;
    }
    if(game->system!=s->platform){
        return 0;
    }
    if(!s->query_length){
        if(!pf_catalog_string(s->catalog,game->title,title,sizeof title)){
            return 1;
        }
        return !s->hide_other_languages||game->rank!=PF_RANK_OTHER_LANGUAGE;
    }
    if(s->hide_other_languages&&game->rank==PF_RANK_OTHER_LANGUAGE){
        return 0;
    }
    if(!pf_catalog_string(s->catalog,game->title,title,sizeof title)){
        return 0;
    }

    size_t title_length=strlen(title);
    for(size_t start=0;start+s->query_length<=title_length;start++){
        size_t offset=0;
        for(;offset<s->query_length;offset++){
            unsigned char title_ch=(unsigned char)title[start+offset];
            unsigned char query_ch=(unsigned char)s->query[offset];
            if(title_ch<128&&query_ch<128){
                title_ch=ascii_upper(title_ch);
                query_ch=ascii_upper(query_ch);
            }
            if(title_ch!=query_ch){
                break;
            }
        }
        if(offset==s->query_length){
            return 1;
        }
    }
    return 0;
}

static void rebuild_matches(pf_launcher *s){
    if(!s->catalog||!s->indexed||!match_buffer_available(s)){
        s->match_count=0;
        return;
    }
    uint32_t count=s->counts[s->platform];
    uint32_t found=0;
    for(uint32_t offset=0;offset<count;offset++){
        uint32_t record=s->first[s->platform]+offset;
        pf_game game;
        if(title_matches(s,record,&game)){
            s->matches[found++]=record;
        }
    }
    s->match_count=found;
}


static uint32_t action_for_column(unsigned column){
    static const uint32_t actions[]={
        PF_SEARCH_SPACE,PF_SEARCH_SPACE,PF_SEARCH_SPACE,
        PF_SEARCH_DELETE,PF_SEARCH_DELETE,
        PF_SEARCH_CLEAR,PF_SEARCH_CLEAR,
        PF_SEARCH_DONE,PF_SEARCH_DONE,PF_SEARCH_DONE
    };
    return actions[column];
}

static void move_search_focus(pf_launcher *s,pf_action action){
    uint32_t focus=s->search_index;
    if(focus==PF_SEARCH_LANGUAGE){
        if(action==PF_UP){
            s->search_index=action_for_column(s->remembered_col);
        }
        return;
    }
    if(focus<PF_SEARCH_KEY_COUNT){
        unsigned row=(unsigned)(focus/10u);
        unsigned column=(unsigned)(focus%10u);
        switch(action){
        case PF_UP:
            if(row>0){
                s->search_index=focus-10u;
            }
            break;
        case PF_DOWN:
            if(row<3){
                s->search_index=focus+10u;
            }else{
                s->remembered_col=column;
                s->search_index=action_for_column(column);
            }
            break;
        case PF_LEFT:
            if(column>0){
                s->search_index=focus-1u;
            }
            break;
        case PF_RIGHT:
            if(column<9){
                s->search_index=focus+1u;
            }
            break;
        default:
            break;
        }
        return;
    }
    switch(action){
    case PF_UP:
        s->search_index=30u+s->remembered_col;
        break;
    case PF_DOWN:
        s->search_index=PF_SEARCH_LANGUAGE;
        break;
    case PF_LEFT:
        if(focus>PF_SEARCH_SPACE){
            s->search_index=focus-1u;
        }
        break;
    case PF_RIGHT:
        if(focus<PF_SEARCH_DONE){
            s->search_index=focus+1u;
        }
        break;
    default:
        break;
    }
}

static int can_insert_space(const pf_launcher *s){
    return s->query_length>0&&s->query_length<PF_LAUNCHER_QUERY_MAX
        &&s->query[s->query_length-1]!=' ';
}

static void edit_search_query(pf_launcher *s){
    static const char keys[PF_SEARCH_KEY_COUNT+1]=
        "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ0123" "456789.-'&";
    uint32_t focus=s->search_index;
    if(focus<PF_SEARCH_KEY_COUNT){
        if(s->query_length<PF_LAUNCHER_QUERY_MAX){
            s->query[s->query_length++]=keys[focus];
        }
    }else if(focus==PF_SEARCH_SPACE){
        if(can_insert_space(s)){
            s->query[s->query_length++]=' ';
        }
    }else if(focus==PF_SEARCH_DELETE){
        if(s->query_length>0){
            s->query_length--;
        }
    }else if(focus==PF_SEARCH_CLEAR){
        s->query_length=0;
    }else if(focus==PF_SEARCH_LANGUAGE){
        s->hide_other_languages=!s->hide_other_languages;
    }
    s->query[s->query_length]='\0';
    rebuild_matches(s);
}

void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s || s->selected>3) return;
    normalize(s);
    if(s->opened){
        if(s->selected!=0||!s->catalog){
            if(a==PF_BACK){
                s->opened=0;
            }
            return;
        }
        index_catalog(s);
        normalize(s);
        if(s->opened==1){
            uint32_t platform=s->platform;
            if(a==PF_BACK){
                s->opened=0;
            }
            if(pf_list_move(&platform,PF_CATALOG_SYSTEM_COUNT,a)){
                s->platform=(unsigned)platform;
            }
            if(a==PF_ACCEPT&&s->counts[s->platform]){
                s->opened=2;
                s->game_index=1;
                s->query[0]='\0';
                s->query_length=0;
                s->hide_other_languages=0;
                s->search_index=0;
                rebuild_matches(s);
            }
        }else if(s->opened==2){
            uint32_t total=s->matches&&s->match_capacity>=s->counts[s->platform]
                ?s->match_count:s->counts[s->platform];
            if(a==PF_BACK){
                s->opened=1;
                s->query[0]='\0';
                s->query_length=0;
                s->hide_other_languages=0;
                s->search_index=0;
                s->remembered_col=0;
                s->game_index=0;
                rebuild_matches(s);
                return;
            }
            if(a==PF_UP){
                if(s->game_index>0){
                    s->game_index--;
                }
            }else if(a==PF_DOWN){
                if(s->game_index<total){
                    s->game_index++;
                }
            }else if(a==PF_LEFT){
                if(s->game_index>1){
                    s->game_index=s->game_index>PF_LAUNCHER_PAGE_ROWS
                        ?s->game_index-PF_LAUNCHER_PAGE_ROWS:1;
                }
            }else if(a==PF_RIGHT&&s->game_index<total){
                uint32_t remaining=total-s->game_index;
                s->game_index+=remaining>PF_LAUNCHER_PAGE_ROWS
                    ?PF_LAUNCHER_PAGE_ROWS:remaining;
            }else if(a==PF_ACCEPT&&s->game_index==0){
                if(s->matches&&s->match_capacity>=s->counts[s->platform]){
                    rebuild_matches(s);
                    s->opened=3;
                    s->search_index=0;
                    s->remembered_col=0;
                }
            }
        }else{
            if(a==PF_BACK){
                s->opened=2;
                s->game_index=s->match_count?1:0;
                return;
            }
            if(a==PF_UP||a==PF_DOWN||a==PF_LEFT||a==PF_RIGHT){
                move_search_focus(s,a);
                return;
            }
            if(a==PF_ACCEPT){
                if(s->search_index==PF_SEARCH_DONE){
                    s->opened=2;
                    s->game_index=s->match_count?1:0;
                    rebuild_matches(s);
                    return;
                }
                edit_search_query(s);
            }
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
static uint32_t visible_game_count(const pf_launcher *st){
    if(st->matches&&st->match_capacity>=st->counts[st->platform]){
        return st->match_count;
    }
    return st->counts[st->platform];
}

static void draw_tools_icon(pf_surface *s,int y,int focused){
    uint32_t color=focused?PF_COLOR_GAMING:PF_COLOR_MUTED;
    pf_round_rect(s,38,y+12,14,12,6,color);
    pf_rect(s,50,y+23,7,3,color);
}

static void draw_tools_summary(pf_surface *s,const pf_launcher *st,int y){
    char summary[64];
    if(!st->query_length&&!st->hide_other_languages){
        snprintf(summary,sizeof summary,"ALL TITLES");
    }else if(st->query_length&&st->hide_other_languages){
        snprintf(summary,sizeof summary,"\"%s\"  NO OTHER LANG",st->query);
    }else if(st->query_length){
        snprintf(summary,sizeof summary,"\"%s\"",st->query);
    }else{
        snprintf(summary,sizeof summary,"NO OTHER LANG");
    }
    pf_text_draw_fit(s,350,y+10,summary,2,PF_COLOR_MUTED,21);
}

static void draw_tools_row(pf_surface *s,const pf_launcher *st,unsigned slot){
    int y=pf_list_row(s,slot,st->game_index==0);
    draw_tools_icon(s,y,st->game_index==0);
    pf_text_draw(s,65,y+10,"SEARCH AND FILTER",2,PF_COLOR_TEXT);
    draw_tools_summary(s,st,y);
}

static void draw_games(pf_surface *s,const pf_launcher *st){
    char title[PF_CATALOG_MAX_STRING+1],info[64];
    uint32_t count=visible_game_count(st);
    uint32_t total=st->counts[st->platform];
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,systems[st->platform],3,PF_COLOR_GAMING);
    if(st->query_length||st->hide_other_languages){
        snprintf(info,sizeof info,"%lu OF %lu ROMS",
                 (unsigned long)count,(unsigned long)total);
    }else{
        rom_count(info,sizeof info,count);
    }
    pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);

    uint32_t start=pf_list_page_start(st->game_index);
    for(uint32_t slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<=count;slot++){
        uint32_t index=start+slot;
        int y;
        if(index==0){
            draw_tools_row(s,st,slot);
            continue;
        }
        y=pf_list_row(s,slot,index==st->game_index);
        uint32_t record;
        if(st->matches&&st->match_capacity>=total){
            record=st->matches[index-1];
        }else{
            record=st->first[st->platform]+index-1;
        }
        pf_game game;
        int readable=pf_catalog_get(st->catalog,record,&game)
            &&game.system==st->platform
            &&pf_catalog_string(st->catalog,game.title,title,sizeof title);
        pf_text_draw_fit(s,34,y+5,readable?title:"UNREADABLE ENTRY",2,
                         readable?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);
        pf_text_draw(s,34,y+23,systems[st->platform],1,PF_COLOR_MUTED);
    }
    if(count){
        pf_list_hint(s,st->game_index,count+1,"NO MATCHING TITLES");
        if(start>0&&(st->query_length||st->hide_other_languages)){
            /* On later filtered pages, keep the route back to filter tools visible. */
            pf_rect(s,PF_MARGIN,PF_LIST_HINT_Y,PF_CONTENT_W-160,8,PF_COLOR_BG);
            pf_text_draw_fit(s,PF_MARGIN,PF_LIST_HINT_Y,
                             "FILTERED  UP TO SEARCH/FILTER  LEFT RIGHT PAGE",
                             1,PF_COLOR_MUTED,48);
        }
    }else{
        pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"LEFT RIGHT PAGE   B BACK",1,PF_COLOR_MUTED);
        pf_text_draw_right(s,616,PF_LIST_HINT_Y,"NO MATCHING TITLES",1,PF_COLOR_MUTED);
    }
    if(st->game_index==0){
        if(!match_buffer_available(st)){
            pf_footer_launcher(s,"SEARCH",0,"SEARCH NEEDS A MATCH BUFFER");
        }else{
            pf_footer_launcher(s,"SEARCH",1,NULL);
        }
    }else if(!count){
        pf_footer_launcher(s,"PLAY",0,"NO MATCHING TITLES");
    }else{
        pf_footer_launcher(s,"PLAY",0,"PLAY NEEDS AN EMULATOR ADAPTER");
    }
}
static void draw_search_key(pf_surface *s,int x,int y,int width,const char *label,
                            int focused,unsigned max_cells){
    int border=focused?PF_COLOR_GAMING:PF_COLOR_BORDER;
    int inset=focused?2:1;
    pf_round_rect(s,x,y,width,38,5,border);
    pf_round_rect(s,x+inset,y+inset,width-2*inset,38-2*inset,4,
                  focused?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
    int label_cells=(int)pf_text_cells(label);
    if(label_cells>(int)max_cells){
        label_cells=(int)max_cells;
    }
    int label_x=x+(width-label_cells*12)/2;
    pf_text_draw_fit(s,label_x,y+10,label,2,PF_COLOR_TEXT,max_cells);
}

static void draw_search(pf_surface *s,const pf_launcher *st){
    static const char keys[PF_SEARCH_KEY_COUNT+1]=
        "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ0123" "456789.-'&";
    static const char *const actions[]={"SPACE","DELETE","CLEAR","DONE"};
    static const unsigned action_columns[]={0,3,5,7};
    static const unsigned action_widths[]={3,2,2,3};
    char title[128],count[48];
    snprintf(title,sizeof title,"SEARCH %s",systems[st->platform]);
    pf_text_draw_fit(s,PF_MARGIN,PF_LIST_TITLE_Y,title,3,PF_COLOR_GAMING,43);
    snprintf(count,sizeof count,"%lu MATCH%s",(unsigned long)st->match_count,
             st->match_count==1?"":"ES");
    pf_text_draw_right(s,604,88,count,2,PF_COLOR_MUTED);

    pf_round_rect(s,PF_MARGIN,PF_LIST_Y,PF_CONTENT_W,PF_LIST_ROW_H,5,PF_COLOR_BORDER);
    pf_round_rect(s,PF_MARGIN+1,PF_LIST_Y+1,PF_CONTENT_W-2,PF_LIST_ROW_H-2,
                  4,PF_COLOR_SURFACE);
    if(st->query_length){
        pf_text_draw(s,34,PF_LIST_Y+10,st->query,2,PF_COLOR_TEXT);
    }else{
        pf_text_draw(s,34,PF_LIST_Y+10,"TYPE TO FILTER TITLES",2,PF_COLOR_MUTED);
    }
    int cursor_x=34;
    if(st->query_length){
        cursor_x+=(int)st->query_length*12;
    }else{
        cursor_x+=(int)pf_text_cells("TYPE TO FILTER TITLES")*12;
    }
    pf_rect(s,cursor_x,PF_LIST_Y+9,8,18,PF_COLOR_GAMING);

    for(unsigned key=0;key<PF_SEARCH_KEY_COUNT;key++){
        unsigned row=key/10;
        unsigned column=key%10;
        int x=27+(int)column*59;
        int y=pf_list_row_y(row+1);
        char label[2]={keys[key],0};
        draw_search_key(s,x,y,55,label,st->search_index==key,1);
    }
    for(unsigned action=0;action<4;action++){
        int x=27+(int)action_columns[action]*59;
        int width=(int)action_widths[action]*59-4;
        int y=pf_list_row_y(5);
        draw_search_key(s,x,y,width,actions[action],
                        st->search_index==PF_SEARCH_SPACE+action,
                        (unsigned)(width/12-1));
    }

    int language_y=pf_list_row(s,6,st->search_index==PF_SEARCH_LANGUAGE);
    pf_text_draw(s,34,language_y+10,"LANGUAGE",2,
                 st->search_index==PF_SEARCH_LANGUAGE?PF_COLOR_TEXT:PF_COLOR_MUTED);
    pf_text_draw_right(s,604,language_y+10,
                       st->hide_other_languages?"HIDE OTHER LANGUAGES":"ALL",2,
                       st->search_index==PF_SEARCH_LANGUAGE?PF_COLOR_TEXT:PF_COLOR_MUTED);
    pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"A TYPE  B KEEP AND RETURN",1,PF_COLOR_MUTED);

    const char *label=st->search_index<PF_SEARCH_KEY_COUNT?"TYPE":"SELECT";
    int enabled=1;
    char disabled_reason[48];
    const char *reason=NULL;
    if(st->search_index<PF_SEARCH_KEY_COUNT){
        enabled=st->query_length<PF_LAUNCHER_QUERY_MAX;
        if(!enabled){
            snprintf(disabled_reason,sizeof disabled_reason,
                     "SEARCH IS LIMITED TO %u CHARACTERS",
                     (unsigned)PF_LAUNCHER_QUERY_MAX);
            reason=disabled_reason;
        }
    }else if(st->search_index==PF_SEARCH_SPACE){
        enabled=can_insert_space(st);
        if(!enabled&&st->query_length>=PF_LAUNCHER_QUERY_MAX){
            snprintf(disabled_reason,sizeof disabled_reason,
                     "SEARCH IS LIMITED TO %u CHARACTERS",
                     (unsigned)PF_LAUNCHER_QUERY_MAX);
            reason=disabled_reason;
        }else if(!enabled&&st->query_length==0){
            reason="SPACE CANNOT BE FIRST";
        }else if(!enabled){
            reason="NO REPEATED SPACES";
        }
    }
    pf_footer_launcher(s,label,enabled,reason);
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
    case PF_SCREEN_SEARCH:
        draw_search(s,&st);
        break;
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
