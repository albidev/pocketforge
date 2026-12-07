#include "pf_keyboard.h"
#include "pf_widgets.h"
#include "pf_text.h"
#include <string.h>
static const char keys[3][41]={
"abcdefghijklmnopqrstuvwxyz0123456789.-_@",
"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_@",
"!#$%&'()*+,/:;<=>?[]^{}`~|\\\"0123456789"
};
void pf_keyboard_clear(pf_keyboard *k){
    volatile unsigned char *p=(volatile unsigned char*)k;
    for(size_t i=0;i<sizeof *k;i++)p[i]=0;
}
void pf_keyboard_init(pf_keyboard *k,unsigned limit,int secret){
    pf_keyboard_clear(k);k->limit=limit>63?63:limit;k->secret=!!secret;
}
int pf_keyboard_insert(pf_keyboard *k,unsigned char ch){
    if(k->result||ch<32||ch>126||k->length>=k->limit||k->length>=63)return 0;
    k->value[k->length++]=(char)ch;k->value[k->length]=0;return 1;
}
void pf_keyboard_input(pf_keyboard *k,pf_action a){
    if(k->result)return;
    if(k->focus>44)k->focus=0;
    if(k->layout>2)k->layout=0;
    unsigned f=k->focus;
    if(a==PF_BACK){pf_keyboard_clear(k);k->result=-1;return;}
    if(a==PF_LEFT&&f%10)k->focus--;
    if(a==PF_RIGHT&&f%10<9&&f<44)k->focus++;
    if(a==PF_UP&&f>=10)k->focus=f>=40?30+(f-40)*2:f-10;
    if(a==PF_DOWN&&f<40)k->focus=f>=30?40+(f-30)/2:f+10;
    if(a!=PF_ACCEPT)return;
    if(f<40){if(keys[k->layout][f])pf_keyboard_insert(k,(unsigned char)keys[k->layout][f]);}
    else if(f==40)k->layout=(k->layout+1)%3;
    else if(f==41)pf_keyboard_insert(k,' ');
    else if(f==42&&k->length)k->value[--k->length]=0;
    else if(f==43&&k->secret)k->reveal=!k->reveal;
    else if(f==44)k->result=1;
}
void pf_keyboard_draw(pf_surface *s,const pf_keyboard *k){
    pf_clear(s,PF_COLOR_BG);pf_header(s,"CONNECTED");
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,k->secret?"PASSWORD":"ENTER TEXT",3,PF_COLOR_CONNECTED);
    char display[64]={0};unsigned n=k->length>63?63:k->length;
    for(unsigned i=0;i<n;i++)display[i]=k->secret&&!k->reveal?'*':k->value[i];
    pf_text_draw_fit(s,PF_MARGIN,PF_LIST_Y,display+(n>49?n-49:0),2,PF_COLOR_TEXT,49);
    pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN,PF_LIST_TITLE_Y+8,k->layout==0?"LOWERCASE":k->layout==1?"UPPERCASE":"SYMBOLS",1,PF_COLOR_MUTED);
    unsigned layout=k->layout<3?k->layout:0;
    for(unsigned i=0;i<40;i++){
        int x=PF_MARGIN+(int)(i%10)*59,y=pf_list_row_y(1+i/10);
        pf_round_rect(s,x,y,55,PF_LIST_ROW_H,4,i==k->focus?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
        char ch[2]={keys[layout][i],0};pf_text_draw(s,x+20,y+12,ch,2,PF_COLOR_TEXT);
    }
    const char *labels[]={"MODE","SPACE","DELETE",k->reveal?"HIDE":"SHOW","DONE"};
    for(unsigned i=0;i<5;i++){
        int x=PF_MARGIN+(int)i*118,y=pf_list_row_y(5);
        pf_round_rect(s,x,y,114,PF_LIST_ROW_H,4,k->focus==40+i?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
        pf_text_draw(s,x+8,y+12,labels[i],2,PF_COLOR_TEXT);
    }
    pf_footer(s,"SELECT",1,PF_COLOR_CONNECTED,0);
}
