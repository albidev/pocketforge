#include "pf_launcher.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
/* Original compact 5x7 uppercase bitmap alphabet, rows encoded as bits. */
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
static void text(pf_surface *s,int x,int y,const char *p,int scale,uint32_t color){
    for(;*p;p++,x+=6*scale){
        int c=toupper((unsigned char)*p);
        const unsigned char *glyph=c>='A'&&c<='Z'?font[c-'A']:c>='0'&&c<='9'?digits[c-'0']:NULL;
        if(!glyph) continue;
        for(int r=0;r<7;r++) for(int b=0;b<5;b++)
            if(glyph[r]&(16>>b)) pf_rect(s,x+b*scale,y+r*scale,scale,scale,color);
    }
}
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const uint32_t colors[]={0x71f5a1,0x83baff,0xc4a0ff,0xf4c77c};
static const char *const systems[PF_CATALOG_SYSTEM_COUNT]={"ARCADE","ATARI","GAME GEAR","GAME BOY","GAME BOY ADVANCE","GAME BOY COLOR","MEGA DRIVE","NES","NEO GEO POCKET","PC ENGINE","PLAYSTATION","MASTER SYSTEM","SUPER NINTENDO","WONDERSWAN"};
static void index_catalog(pf_launcher *s){
    if(s->indexed)return;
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
    if(s->opened){
        if(s->selected!=0||!s->catalog){if(a==PF_BACK)s->opened=0;return;}
        if(s->opened==1){
            if(a==PF_BACK)s->opened=0;
            if(a==PF_UP&&s->platform)s->platform--;
            if(a==PF_DOWN&&s->platform<13)s->platform++;
            if(a==PF_LEFT)s->platform=s->platform>=7?s->platform-7:0;
            if(a==PF_RIGHT)s->platform=s->platform<7?s->platform+7:13;
            if(a==PF_ACCEPT&&s->counts[s->platform]){s->opened=2;s->game_index=0;}
        }else{
            uint32_t n=s->counts[s->platform];
            if(a==PF_BACK)s->opened=1;
            if(a==PF_UP&&s->game_index)s->game_index--;
            if(a==PF_DOWN&&s->game_index<n-1)s->game_index++;
            if(a==PF_LEFT)s->game_index=s->game_index>7?s->game_index-7:0;
            if(a==PF_RIGHT)s->game_index=n-1-s->game_index>7?s->game_index+7:n-1;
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
    rounded(s,x,y,60,60,12,0x26372e);
    if(i==0){
        rounded(s,x+9,y+16,42,29,10,c);
        rounded(s,x+12,y+19,36,23,7,0x26372e);
        pf_rect(s,x+17,y+29,13,3,c);pf_rect(s,x+22,y+24,3,13,c);
        pf_rect(s,x+36,y+25,4,4,c);pf_rect(s,x+41,y+34,4,4,c);
    }else if(i==1){
        for(int j=0;j<4;j++) rounded(s,x+12+j%2*20,y+12+j/2*20,16,16,3,c);
    }else if(i==2){
        rounded(s,x+9,y+13,42,34,5,c);rounded(s,x+12,y+16,36,28,3,0x26372e);
        for(int j=0;j<8;j++){pf_rect(s,x+18+j,y+22+j,3,3,c);pf_rect(s,x+18+j,y+36-j,3,3,c);}
        pf_rect(s,x+31,y+36,11,3,c);
    }else{
        pf_rect(s,x+28,y+12,4,36,c);pf_rect(s,x+12,y+28,36,4,c);
        rounded(s,x+23,y+23,14,14,7,c);
        rounded(s,x+8,y+25,10,10,5,c);rounded(s,x+42,y+25,10,10,5,c);
        rounded(s,x+25,y+8,10,10,5,c);rounded(s,x+25,y+42,10,10,5,c);
    }
}
void pf_launcher_draw(pf_surface *s,const pf_launcher *state){
    if(!state||state->selected>3)return;
    pf_clear(s,0x101713);
    rounded(s,24,20,36,36,8,0x71f5a1);
    text(s,34,27,"F",3,0x101713);
    text(s,72,20,"POCKETFORGE",3,0xf1f5f2);
    text(s,72,47,"PLAY BUILD HACK",2,0x71f5a1);
    rounded(s,520,24,96,26,12,0x26372e);
    text(s,530,31,"DESKTOP",2,0x91aa9a);
    if(state->opened&&state->selected==0&&state->catalog){
        char title[1024], info[64];
        pf_catalog *c=state->catalog;
        if(state->opened==1){
            snprintf(info,sizeof info,"PLATFORMS   %u ROMS",(unsigned)c->count);
            text(s,24,82,info,3,0x71f5a1);
            unsigned start=state->platform/7*7;
            for(unsigned i=start;i<start+7;i++){
                int y=120+(int)(i-start)*42;
                rounded(s,24,y,592,38,5,i==state->platform?0x20392b:0x1a2420);
                uint32_t accent=i==state->platform?0x71f5a1:0x91aa9a;
                if(i==0){
                    pf_rect(s,35,y+7,16,24,accent);
                    pf_rect(s,38,y+10,10,9,0x1a2420);
                    pf_rect(s,38,y+23,4,3,0x1a2420);
                }else if(i==10){
                    rounded(s,34,y+9,20,20,10,accent);
                    rounded(s,41,y+16,6,6,3,0x1a2420);
                }else if(i==2||i==3||i==4||i==5||i==8||i==13){
                    rounded(s,35,y+7,17,24,3,accent);
                    pf_rect(s,38,y+10,11,9,0x1a2420);
                    pf_rect(s,38,y+23,5,2,0x1a2420);
                    pf_rect(s,46,y+23,3,3,0x1a2420);
                }else{
                    rounded(s,33,y+12,23,15,5,accent);
                    pf_rect(s,37,y+18,7,2,0x1a2420);
                    pf_rect(s,39,y+15,2,8,0x1a2420);
                    pf_rect(s,48,y+17,3,3,0x1a2420);
                }
                text(s,65,y+10,systems[i],2,0xf1f5f2);
                snprintf(info,sizeof info,"%u ROMS",(unsigned)state->counts[i]);
                text(s,604-(int)strlen(info)*12,y+10,info,2,0x91aa9a);
            }
        }else{
        uint32_t n=state->counts[state->platform];
        snprintf(info,sizeof info,"%s",systems[state->platform]);
        text(s,24,82,info,3,0x71f5a1);
        uint32_t start=state->game_index/7*7;
        for(uint32_t i=start;i<n&&i-start<7;i++){
            pf_game g;
            if(!pf_catalog_get(c,state->first[state->platform]+i,&g)||!pf_catalog_string(c,g.title,title,sizeof title))continue;
            int y=120+(int)(i-start)*42;
            rounded(s,24,y,592,38,5,i==state->game_index?0x20392b:0x1a2420);
            title[48]=0;
            text(s,34,y+5,title,2,0xf1f5f2);
            text(s,34,y+23,systems[g.system],1,0x91aa9a);
        }
        }
        if(!c->count)text(s,24,150,"EMPTY CATALOG",2,0x91aa9a);
        text(s,24,418,"LEFT RIGHT PAGE   B BACK",1,0x91aa9a);
    }else if(state->opened){
        text(s,24,120,names[state->selected],4,colors[state->selected]);
        text(s,24,190,"BACKEND NOT CONNECTED",2,0xf1f5f2);
        text(s,24,230,"PRESS B TO RETURN",2,0x91aa9a);
    }else for(unsigned i=0;i<4;i++){
        int x=24+(i%2)*306,y=80+(i/2)*173;
        rounded(s,x,y,286,154,13,i==state->selected?colors[i]:0x34463b);
        rounded(s,x+2,y+2,282,150,11,i==state->selected?0x20392b:0x1a2420);
        icon(s,x+18,y+15,i,colors[i]);
        text(s,x+18,y+90,names[i],3,0xf1f5f2);
        text(s,x+18,y+120,desc[i],2,0x91aa9a);
    }
    pf_rect(s,24,430,592,1,0x34463b);
    rounded(s,24,441,24,24,12,0x71f5a1);
    text(s,31,446,"A",2,0x101713);
    text(s,56,446,"SELECT",2,0x91aa9a);
    rounded(s,145,441,24,24,12,0x34463b);
    text(s,152,446,"B",2,0xf1f5f2);
    text(s,177,446,"BACK",2,0x91aa9a);
}
