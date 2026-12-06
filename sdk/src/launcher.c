#include "pf_launcher.h"
#include <ctype.h>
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
static void text(pf_surface *s,int x,int y,const char *p,int scale,uint32_t color){
    for(;*p;p++,x+=6*scale){
        int c=toupper((unsigned char)*p);
        if(c<'A'||c>'Z') continue;
        for(int r=0;r<7;r++) for(int b=0;b<5;b++)
            if(font[c-'A'][r]&(16>>b)) pf_rect(s,x+b*scale,y+r*scale,scale,scale,color);
    }
}
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const uint32_t colors[]={0x71f5a1,0x83baff,0xc4a0ff,0xf4c77c};
void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s || s->selected>3) return;
    if(s->opened){if(a==PF_BACK)s->opened=0;return;}
    switch(a){
    case PF_UP: if(s->selected>=2)s->selected-=2;break;
    case PF_DOWN: if(s->selected<2)s->selected+=2;break;
    case PF_LEFT: if(s->selected%2)s->selected--;break;
    case PF_RIGHT: if(!(s->selected%2))s->selected++;break;
    case PF_ACCEPT:s->opened=1;break;
    case PF_BACK:break;
    }
}
void pf_launcher_draw(pf_surface *s,const pf_launcher *state){
    if(!state||state->selected>3)return;
    pf_clear(s,0x101713);
    text(s,24,20,"POCKETFORGE",4,0x71f5a1);
    text(s,24,54,"PLAY BUILD HACK",2,0x91aa9a);
    if(state->opened){
        text(s,24,120,names[state->selected],4,colors[state->selected]);
        text(s,24,190,"BACKEND NOT CONNECTED",2,0xf1f5f2);
        text(s,24,230,"PRESS B TO RETURN",2,0x91aa9a);
    }else for(unsigned i=0;i<4;i++){
        int x=24+(i%2)*306,y=80+(i/2)*173;
        pf_rect(s,x,y,286,154,i==state->selected?colors[i]:0x34463b);
        pf_rect(s,x+3,y+3,280,148,i==state->selected?0x20392b:0x1a2420);
        pf_rect(s,x+22,y+22,48,5,colors[i]);
        pf_rect(s,x+22,y+22,5,40,colors[i]);
        pf_rect(s,x+22,y+57,48,5,colors[i]);
        pf_rect(s,x+65,y+22,5,40,colors[i]);
        text(s,x+22,y+90,names[i],3,0xf1f5f2);
        text(s,x+22,y+120,desc[i],2,0x91aa9a);
    }
    pf_rect(s,24,430,592,1,0x34463b);
    text(s,24,447,"A SELECT   B BACK",2,0x91aa9a);
}
