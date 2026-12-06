#include "pf_launcher.h"
#include <stdio.h>
#include <string.h>
/* Original compact 5x7 bitmap glyphs, rows encoded as bits (16 = leftmost column). */
static const unsigned char font[26][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
static const unsigned char digits[10][7]={{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
/* Common title punctuation. */
static const char punct_chars[]=".,-':!?()&/+";
static const unsigned char punct[][7]={
{0,0,0,0,0,12,12},{0,0,0,0,12,4,8},{0,0,0,31,0,0,0},{4,4,8,0,0,0,0},
{0,12,12,0,12,12,0},{4,4,4,4,4,0,4},{14,17,1,2,4,0,4},{2,4,8,8,8,4,2},
{8,4,2,2,2,4,8},{12,18,20,8,21,18,13},{1,1,2,4,8,16,16},{0,4,4,31,4,4,0}};
/* Visible fallback for characters the font cannot draw (never silently omitted). */
static const unsigned char fallback[7]={31,17,17,17,17,17,31};
#define TEXT_ADVANCE 6
#define TITLE_CELLS 47u /* scale-2 cells that fit a list row between x=34 and x=604 */
#define COL_BG 0x101713u
#define COL_SURFACE 0x1a2420u
#define COL_FOCUS 0x20392bu
#define COL_BORDER 0x34463bu
#define COL_ICON 0x26372eu
#define COL_TEXT 0xf1f5f2u
#define COL_MUTED 0x91aa9au
#define COL_GAMING 0x71f5a1u
/* Decodes one UTF-8 code point. Malformed input (bad lead or continuation byte,
 * overlong form, surrogate, > U+10FFFF) yields U+FFFD and advances one byte, so it
 * is drawn as the visible fallback glyph and never read past the terminating NUL. */
static uint32_t next_cp(const char **text){
    static const uint32_t min_cp[5]={0,0,0x80,0x800,0x10000};
    const unsigned char *p=(const unsigned char *)*text;
    uint32_t cp; size_t len;
    if(p[0]<0x80){*text+=1;return p[0];}
    if(p[0]>=0xc2&&p[0]<=0xdf){len=2;cp=p[0]&0x1f;}
    else if(p[0]>=0xe0&&p[0]<=0xef){len=3;cp=p[0]&0x0f;}
    else if(p[0]>=0xf0&&p[0]<=0xf4){len=4;cp=p[0]&0x07;}
    else{*text+=1;return 0xfffd;}
    for(size_t i=1;i<len;i++){
        if((p[i]&0xc0)!=0x80){*text+=1;return 0xfffd;}
        cp=(cp<<6)|(p[i]&0x3f);
    }
    if(cp<min_cp[len]||(cp>=0xd800&&cp<=0xdfff)||cp>0x10ffff){*text+=1;return 0xfffd;}
    *text+=len;
    return cp;
}
static const unsigned char *glyph_for(uint32_t cp){
    if(cp>='a'&&cp<='z')cp-='a'-'A';
    if(cp>='A'&&cp<='Z')return font[cp-'A'];
    if(cp>='0'&&cp<='9')return digits[cp-'0'];
    if(cp==' ')return NULL;
    const char *hit=cp<0x80?strchr(punct_chars,(int)cp):NULL;
    if(hit&&*hit)return punct[hit-punct_chars];
    return fallback;
}
static unsigned text_cells(const char *p){
    unsigned n=0;
    while(*p){next_cp(&p);n++;}
    return n;
}
/* Draws at most max_cells cells; longer text ends with "..." inside the limit. */
static void text_fit(pf_surface *s,int x,int y,const char *p,int scale,uint32_t color,unsigned max_cells){
    unsigned total=text_cells(p), limit=total<=max_cells?total:(max_cells>3?max_cells-3:0);
    for(unsigned cell=0;*p&&cell<limit;cell++,x+=TEXT_ADVANCE*scale){
        const unsigned char *glyph=glyph_for(next_cp(&p));
        if(!glyph)continue;
        for(int r=0;r<7;r++) for(int b=0;b<5;b++)
            if(glyph[r]&(16>>b)) pf_rect(s,x+b*scale,y+r*scale,scale,scale,color);
    }
    if(total>max_cells) text_fit(s,x,y,"...",scale,color,3);
}
static void text(pf_surface *s,int x,int y,const char *p,int scale,uint32_t color){
    text_fit(s,x,y,p,scale,color,~0u);
}
/* Right-aligned so the last cell ends at right_edge-1 minus the glyph gap. */
static void text_right(pf_surface *s,int right_edge,int y,const char *p,int scale,uint32_t color){
    text(s,right_edge-(int)text_cells(p)*TEXT_ADVANCE*scale,y,p,scale,color);
}
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const uint32_t colors[]={0x71f5a1,0x83baff,0xc4a0ff,0xf4c77c};
static const char *const systems[PF_CATALOG_SYSTEM_COUNT]={"ARCADE","ATARI","GAME GEAR","GAME BOY","GAME BOY ADVANCE","GAME BOY COLOR","MEGA DRIVE","NES","NEO GEO POCKET","PC ENGINE","PLAYSTATION","MASTER SYSTEM","SUPER NINTENDO","WONDERSWAN"};
static const char *const screen_names[]={"home","mode","platforms","games"};
static const char *const action_names[]={"up","down","left","right","accept","back"};
const char *pf_launcher_screen_name(pf_screen screen){
    return (unsigned)screen<4u?screen_names[screen]:"unknown";
}
const char *pf_launcher_action_name(pf_action action){
    return (unsigned)action<6u?action_names[action]:"unknown";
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
static uint32_t page_back(uint32_t index){
    return index>=PF_LAUNCHER_PAGE_ROWS?index-PF_LAUNCHER_PAGE_ROWS:0;
}
static uint32_t page_forward(uint32_t index,uint32_t count){
    return count-1-index>PF_LAUNCHER_PAGE_ROWS?index+PF_LAUNCHER_PAGE_ROWS:count-1;
}
void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s || s->selected>3) return;
    normalize(s);
    if(s->opened){
        if(s->selected!=0||!s->catalog){if(a==PF_BACK)s->opened=0;return;}
        index_catalog(s);
        normalize(s);
        if(s->opened==1){
            if(a==PF_BACK)s->opened=0;
            if(a==PF_UP&&s->platform)s->platform--;
            if(a==PF_DOWN&&s->platform<PF_CATALOG_SYSTEM_COUNT-1)s->platform++;
            if(a==PF_LEFT)s->platform=page_back(s->platform);
            if(a==PF_RIGHT)s->platform=page_forward(s->platform,PF_CATALOG_SYSTEM_COUNT);
            if(a==PF_ACCEPT&&s->counts[s->platform]){s->opened=2;s->game_index=0;}
        }else{
            uint32_t n=s->counts[s->platform];
            if(a==PF_BACK)s->opened=1;
            if(a==PF_UP&&s->game_index)s->game_index--;
            if(a==PF_DOWN&&s->game_index<n-1)s->game_index++;
            if(a==PF_LEFT)s->game_index=page_back(s->game_index);
            if(a==PF_RIGHT)s->game_index=page_forward(s->game_index,n);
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
static void rounded(pf_surface *s,int x,int y,int w,int h,int radius,uint32_t color){
    for(int row=0;row<h;row++){
        int dy=row<radius?radius-1-row:row>=h-radius?row-(h-radius):0;
        int inset=0;
        while(inset<radius && (radius-inset)*(radius-inset)+dy*dy>radius*radius) inset++;
        pf_rect(s,x+inset,y+row,w-2*inset,1,color);
    }
}
static void icon(pf_surface *s,int x,int y,unsigned i,uint32_t c){
    rounded(s,x,y,60,60,12,COL_ICON);
    if(i==0){
        rounded(s,x+9,y+16,42,29,10,c);
        rounded(s,x+12,y+19,36,23,7,COL_ICON);
        pf_rect(s,x+17,y+29,13,3,c);pf_rect(s,x+22,y+24,3,13,c);
        pf_rect(s,x+36,y+25,4,4,c);pf_rect(s,x+41,y+34,4,4,c);
    }else if(i==1){
        for(int j=0;j<4;j++) rounded(s,x+12+j%2*20,y+12+j/2*20,16,16,3,c);
    }else if(i==2){
        rounded(s,x+9,y+13,42,34,5,c);rounded(s,x+12,y+16,36,28,3,COL_ICON);
        for(int j=0;j<8;j++){pf_rect(s,x+18+j,y+22+j,3,3,c);pf_rect(s,x+18+j,y+36-j,3,3,c);}
        pf_rect(s,x+31,y+36,11,3,c);
    }else{
        pf_rect(s,x+28,y+12,4,36,c);pf_rect(s,x+12,y+28,36,4,c);
        rounded(s,x+23,y+23,14,14,7,c);
        rounded(s,x+8,y+25,10,10,5,c);rounded(s,x+42,y+25,10,10,5,c);
        rounded(s,x+25,y+8,10,10,5,c);rounded(s,x+25,y+42,10,10,5,c);
    }
}
static void platform_icon(pf_surface *s,unsigned i,int y,uint32_t accent){
    if(i==0){
        pf_rect(s,35,y+7,16,24,accent);
        pf_rect(s,38,y+10,10,9,COL_SURFACE);
        pf_rect(s,38,y+23,4,3,COL_SURFACE);
    }else if(i==10){
        rounded(s,34,y+9,20,20,10,accent);
        rounded(s,41,y+16,6,6,3,COL_SURFACE);
    }else if(i==2||i==3||i==4||i==5||i==8||i==13){
        rounded(s,35,y+7,17,24,3,accent);
        pf_rect(s,38,y+10,11,9,COL_SURFACE);
        pf_rect(s,38,y+23,5,2,COL_SURFACE);
        pf_rect(s,46,y+23,3,3,COL_SURFACE);
    }else{
        rounded(s,33,y+12,23,15,5,accent);
        pf_rect(s,37,y+18,7,2,COL_SURFACE);
        pf_rect(s,39,y+15,2,8,COL_SURFACE);
        pf_rect(s,48,y+17,3,3,COL_SURFACE);
    }
}
static void rom_count(char *out,size_t size,uint32_t n){
    snprintf(out,size,"%lu %s",(unsigned long)n,n==1?"ROM":"ROMS");
}
/* Footer: A action (enabled or disabled with a reason), B BACK. */
static void footer(pf_surface *s,const char *a_label,int a_enabled,const char *reason){
    int bx=56+(int)text_cells(a_label)*12+17;
    pf_rect(s,24,430,592,1,COL_BORDER);
    rounded(s,24,441,24,24,12,a_enabled?COL_GAMING:COL_BORDER);
    text(s,31,446,"A",2,a_enabled?COL_BG:COL_MUTED);
    text(s,56,446,a_label,2,COL_MUTED);
    rounded(s,bx,441,24,24,12,COL_BORDER);
    text(s,bx+7,446,"B",2,COL_TEXT);
    text(s,bx+32,446,"BACK",2,COL_MUTED);
    if(reason)text_right(s,616,450,reason,1,COL_MUTED);
}
static void list_hint(pf_surface *s,uint32_t index,uint32_t count){
    char page[48];
    text(s,24,418,"LEFT RIGHT PAGE   B BACK",1,COL_MUTED);
    if(!count){text_right(s,616,418,"EMPTY CATALOG",1,COL_MUTED);return;}
    snprintf(page,sizeof page,"PAGE %lu OF %lu",(unsigned long)(index/PF_LAUNCHER_PAGE_ROWS+1),
             (unsigned long)((count+PF_LAUNCHER_PAGE_ROWS-1)/PF_LAUNCHER_PAGE_ROWS));
    text_right(s,616,418,page,1,COL_MUTED);
}
static void draw_platforms(pf_surface *s,const pf_launcher *st){
    char info[64];
    snprintf(info,sizeof info,"PLATFORMS   ");
    rom_count(info+strlen(info),sizeof info-strlen(info),st->catalog->count);
    text(s,24,82,info,3,COL_GAMING);
    unsigned start=st->platform/PF_LAUNCHER_PAGE_ROWS*PF_LAUNCHER_PAGE_ROWS;
    for(unsigned i=start;i<start+PF_LAUNCHER_PAGE_ROWS&&i<PF_CATALOG_SYSTEM_COUNT;i++){
        int y=120+(int)(i-start)*42;
        rounded(s,24,y,592,38,5,i==st->platform?COL_FOCUS:COL_SURFACE);
        platform_icon(s,i,y,i==st->platform?COL_GAMING:COL_MUTED);
        text(s,65,y+10,systems[i],2,COL_TEXT);
        rom_count(info,sizeof info,st->counts[i]);
        text_right(s,604,y+10,info,2,COL_MUTED);
    }
    list_hint(s,st->platform,st->catalog->count?PF_CATALOG_SYSTEM_COUNT:0);
    if(st->counts[st->platform])footer(s,"SELECT",1,NULL);
    else footer(s,"SELECT",0,"NO GAMES ON THIS PLATFORM");
}
static void draw_games(pf_surface *s,const pf_launcher *st){
    char title[PF_CATALOG_MAX_STRING+1], info[32];
    pf_catalog *c=st->catalog;
    uint32_t n=st->counts[st->platform];
    text(s,24,82,systems[st->platform],3,COL_GAMING);
    rom_count(info,sizeof info,n);
    text_right(s,604,88,info,2,COL_MUTED);
    uint32_t start=st->game_index/PF_LAUNCHER_PAGE_ROWS*PF_LAUNCHER_PAGE_ROWS;
    for(uint32_t i=start;i<n&&i-start<PF_LAUNCHER_PAGE_ROWS;i++){
        pf_game g;
        int y=120+(int)(i-start)*42, ok;
        rounded(s,24,y,592,38,5,i==st->game_index?COL_FOCUS:COL_SURFACE);
        ok=pf_catalog_get(c,st->first[st->platform]+i,&g)&&g.system==st->platform
           &&pf_catalog_string(c,g.title,title,sizeof title);
        text_fit(s,34,y+5,ok?title:"UNREADABLE ENTRY",2,ok?COL_TEXT:COL_MUTED,TITLE_CELLS);
        text(s,34,y+23,systems[st->platform],1,COL_MUTED);
    }
    list_hint(s,st->game_index,n);
    footer(s,"PLAY",0,"PLAY NEEDS AN EMULATOR ADAPTER");
}
void pf_launcher_draw(pf_surface *s,const pf_launcher *state){
    if(!state||state->selected>3)return;
    pf_launcher st=*state;
    normalize(&st);
    pf_clear(s,COL_BG);
    rounded(s,24,20,36,36,8,COL_GAMING);
    text(s,34,27,"F",3,COL_BG);
    text(s,72,20,"POCKETFORGE",3,COL_TEXT);
    text(s,72,47,"PLAY BUILD HACK",2,COL_GAMING);
    rounded(s,520,24,96,26,12,COL_ICON);
    text(s,530,31,"DESKTOP",2,COL_MUTED);
    switch(pf_launcher_screen(&st)){
    case PF_SCREEN_PLATFORMS: draw_platforms(s,&st);break;
    case PF_SCREEN_GAMES: draw_games(s,&st);break;
    case PF_SCREEN_MODE:
        text(s,24,120,names[st.selected],4,colors[st.selected]);
        text(s,24,190,st.selected==0?"NO CATALOG LOADED":"BACKEND NOT CONNECTED",2,COL_TEXT);
        text(s,24,230,"PRESS B TO RETURN",2,COL_MUTED);
        footer(s,"SELECT",0,"NOTHING TO SELECT");
        break;
    case PF_SCREEN_HOME:
        for(unsigned i=0;i<4;i++){
            int x=24+(i%2)*306,y=80+(i/2)*173;
            rounded(s,x,y,286,154,13,i==st.selected?colors[i]:COL_BORDER);
            rounded(s,x+2,y+2,282,150,11,i==st.selected?COL_FOCUS:COL_SURFACE);
            icon(s,x+18,y+15,i,colors[i]);
            text(s,x+18,y+90,names[i],3,COL_TEXT);
            text(s,x+18,y+120,desc[i],2,COL_MUTED);
        }
        footer(s,"SELECT",1,NULL);
        break;
    }
}
