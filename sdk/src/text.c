#include "pf_text.h"
#include <string.h>
/* Original compact 5x7 bitmap glyphs, rows encoded as bits (16 = leftmost column). */
static const unsigned char letters[26][PF_GLYPH_H]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
static const unsigned char digits[10][PF_GLYPH_H]={{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
/* Common title punctuation. */
static const char punct_chars[]=".,-':!?()&/+";
static const unsigned char punct[][PF_GLYPH_H]={
{0,0,0,0,0,12,12},{0,0,0,0,12,4,8},{0,0,0,31,0,0,0},{4,4,8,0,0,0,0},
{0,12,12,0,12,12,0},{4,4,4,4,4,0,4},{14,17,1,2,4,0,4},{2,4,8,8,8,4,2},
{8,4,2,2,2,4,8},{12,18,20,8,21,18,13},{1,1,2,4,8,16,16},{0,4,4,31,4,4,0}};
/* Visible fallback for characters the font cannot draw (never silently omitted). */
static const unsigned char fallback[PF_GLYPH_H]={31,17,17,17,17,17,31};

uint32_t pf_utf8_next(const char **text){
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
const unsigned char *pf_text_glyph(uint32_t cp){
    if(cp>='a'&&cp<='z')cp-='a'-'A';
    if(cp>='A'&&cp<='Z')return letters[cp-'A'];
    if(cp>='0'&&cp<='9')return digits[cp-'0'];
    if(cp==' ')return NULL;
    const char *hit=cp<0x80?strchr(punct_chars,(int)cp):NULL;
    if(hit&&*hit)return punct[hit-punct_chars];
    return fallback;
}
int pf_text_is_fallback(uint32_t cp){
    return pf_text_glyph(cp)==fallback;
}
unsigned pf_text_cells(const char *p){
    unsigned n=0;
    if(!p)return 0;
    while(*p){pf_utf8_next(&p);n++;}
    return n;
}
void pf_text_draw_fit(pf_surface *s,int x,int y,const char *p,int scale,uint32_t rgb,unsigned max_cells){
    if(!p)return;
    unsigned total=pf_text_cells(p), limit=total<=max_cells?total:(max_cells>3?max_cells-3:0);
    for(unsigned cell=0;*p&&cell<limit;cell++,x+=PF_TEXT_ADVANCE*scale){
        const unsigned char *glyph=pf_text_glyph(pf_utf8_next(&p));
        if(!glyph)continue;
        for(int r=0;r<PF_GLYPH_H;r++) for(int b=0;b<PF_GLYPH_W;b++)
            if(glyph[r]&(16>>b)) pf_rect(s,x+b*scale,y+r*scale,scale,scale,rgb);
    }
    if(total>max_cells) pf_text_draw_fit(s,x,y,PF_TEXT_ELLIPSIS,scale,rgb,3);
}
void pf_text_draw(pf_surface *s,int x,int y,const char *p,int scale,uint32_t rgb){
    pf_text_draw_fit(s,x,y,p,scale,rgb,~0u);
}
void pf_text_draw_right(pf_surface *s,int right_edge,int y,const char *p,int scale,uint32_t rgb){
    pf_text_draw(s,right_edge-(int)pf_text_cells(p)*PF_TEXT_ADVANCE*scale,y,p,scale,rgb);
}
