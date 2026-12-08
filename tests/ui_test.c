/* Unit tests for the shared UI SDK (Q05): pf_text (UTF-8 decoding, glyphs, fit,
 * right alignment), pf_widgets (list geometry, paging, footer, header) and
 * pf_theme (mode accents). Public API only; launcher frames are covered by
 * tests/launcher_test.c frame hashes. The UTF-8 cases come from the Q03 review:
 * catalog strings are validated at open, so malformed input is reachable only if
 * the file changes after open, and it must still fail visibly. */
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "pf_text.h"
#include "pf_theme.h"
#include "pf_widgets.h"

static int failures;
#define CHECK(cond, ...) do { if(!(cond)){ fprintf(stderr,"FAIL %s:%d: ",__FILE__,__LINE__); \
    fprintf(stderr,__VA_ARGS__); fputc('\n',stderr); failures++; } } while(0)

static uint32_t pixels[PF_SCREEN_W*PF_SCREEN_H];
static pf_surface surf={pixels,PF_SCREEN_W,PF_SCREEN_H,PF_SCREEN_W};
static uint32_t px(int x,int y){ return pixels[y*PF_SCREEN_W+x]; }
static void clear(void){ pf_clear(&surf,PF_COLOR_BG); }
/* Leftmost (or rightmost) column in [x0,x1) of row band [y0,y1) holding color c, or -1. */
static int col_with(int x0,int x1,int y0,int y1,uint32_t c,int from_right){
    for(int i=0;i<x1-x0;i++){
        int x=from_right?x1-1-i:x0+i;
        for(int y=y0;y<y1;y++) if(px(x,y)==c) return x;
    }
    return -1;
}

static void expect_cps(const char *name,const char *in,const uint32_t *cps,size_t n){
    const char *p=in; size_t i=0;
    while(*p&&i<n){
        uint32_t cp=pf_utf8_next(&p);
        CHECK(cp==cps[i],"%s[%zu]: U+%04lX != U+%04lX",name,i,(unsigned long)cp,(unsigned long)cps[i]);
        i++;
    }
    CHECK(!*p&&i==n,"%s: decoded %zu of %zu code points",name,i,n);
}

static void test_utf8(void){
    const uint32_t ok[]={'A',0xe9,0x661f,0x1f600};
    expect_cps("valid","A\xc3\xa9\xe6\x98\x9f\xf0\x9f\x98\x80",ok,4);
    const uint32_t r3[]={0xfffd,0xfffd,0xfffd}, r4[]={0xfffd,0xfffd,0xfffd,0xfffd}, r2[]={0xfffd,0xfffd};
    expect_cps("overlong3","\xe0\x80\xa0",r3,3);          /* overlong U+0020 */
    expect_cps("overlong4","\xf0\x80\x80\xa0",r4,4);
    expect_cps("overlong3_max","\xe0\x9f\xbf",r3,3);     /* overlong U+07FF: boundary of the 3-byte minimum */
    expect_cps("overlong4_max","\xf0\x8f\xbf\xbf",r4,4); /* overlong U+FFFF: boundary of the 4-byte minimum */
    const uint32_t mins[]={0x80,0x800,0x10000,0x10ffff};
    expect_cps("minimal_forms","\xc2\x80\xe0\xa0\x80\xf0\x90\x80\x80\xf4\x8f\xbf\xbf",mins,4);
    expect_cps("surrogate","\xed\xa0\x80",r3,3);          /* U+D800 */
    expect_cps("too_large","\xf4\x90\x80\x80",r4,4);      /* U+110000 */
    expect_cps("c0_lead","\xc0\xa0",r2,2);
    const uint32_t trunc[]={'A',0xfffd}, lone[]={0xfffd,'B'};
    expect_cps("truncated","A\xe6",trunc,2);              /* truncated before NUL */
    expect_cps("lone_continuation","\x80""B",lone,2);
}

static void test_glyphs(void){
    CHECK(pf_text_is_fallback(0xfffd)&&pf_text_is_fallback(0x661f),"non-font code points use the fallback box");
    CHECK(pf_text_glyph(' ')==NULL,"space has no glyph");
    CHECK(!pf_text_is_fallback('?')&&!pf_text_is_fallback('&')&&!pf_text_is_fallback('9'),"punctuation and digits have glyphs");
    CHECK(!pf_text_is_fallback('_'),"underscore has a glyph (store status names, file names)");
    CHECK(pf_text_glyph('a')==pf_text_glyph('A'),"lowercase draws uppercase");
    CHECK(pf_text_cells("A\xc3\xa9Z")==3&&pf_text_cells("")==0&&pf_text_cells(NULL)==0,"cells count code points");
}

static void test_text_layout(void){
    /* Right alignment: last lit column is right_edge - glyph gap - 1 at any scale. */
    for(int scale=1;scale<=3;scale++){
        clear();
        pf_text_draw_right(&surf,604,100,"10",scale,PF_COLOR_TEXT);
        int right=col_with(0,PF_SCREEN_W,100,100+PF_GLYPH_H*scale,PF_COLOR_TEXT,1);
        CHECK(right==604-scale-1,"scale %d right edge %d != %d",scale,right,604-scale-1);
    }
    /* Fit: 10 cells into 6 -> 3 glyph cells + "..." and nothing past 6 cells. */
    clear();
    pf_text_draw_fit(&surf,10,10,"ABCDEFGHIJ",1,PF_COLOR_TEXT,6);
    CHECK(col_with(10+6*PF_TEXT_ADVANCE,PF_SCREEN_W,10,17,PF_COLOR_TEXT,0)==-1,"fit draws past its cell limit");
    CHECK(px(10+3*PF_TEXT_ADVANCE+1,15)==PF_COLOR_TEXT,"ellipsis dot missing in cell 4");
    /* Exactly fitting text is not truncated. */
    clear();
    pf_text_draw_fit(&surf,10,10,"ABCDEF",1,PF_COLOR_TEXT,6);
    CHECK(px(10+5*PF_TEXT_ADVANCE+1,10)==PF_COLOR_TEXT,"last cell of exact-fit text missing (F top bar)");
    /* Fallback box is drawn, not skipped. */
    clear();
    pf_text_draw(&surf,10,10,"\xe6\x98\x9f",1,PF_COLOR_TEXT);
    CHECK(px(10,10)==PF_COLOR_TEXT&&px(14,16)==PF_COLOR_TEXT&&px(12,13)==PF_COLOR_BG,"fallback box shape");
    /* Clipping at the surface edges must not write out of bounds (sanitizer). */
    pf_text_draw(&surf,PF_SCREEN_W-3,PF_SCREEN_H-3,"WW",3,PF_COLOR_TEXT);
    pf_text_draw(&surf,-20,-20,"WW",3,PF_COLOR_TEXT);
}

static void test_list(void){
    CHECK(pf_list_row_y(0)==PF_LIST_Y&&pf_list_row_y(6)==PF_LIST_Y+6*PF_LIST_PITCH,"row y");
    CHECK(pf_list_row_y(6)+PF_LIST_ROW_H<PF_LIST_HINT_Y,"last row overlaps the hint");
    CHECK(PF_LIST_HINT_Y+PF_GLYPH_H<PF_FOOTER_RULE_Y,"hint overlaps the footer rule");
    clear();
    int y=pf_list_row(&surf,2,1);
    CHECK(y==PF_LIST_Y+2*PF_LIST_PITCH,"row returns its y");
    CHECK(px(PF_MARGIN+10,y+19)==PF_COLOR_FOCUS&&px(PF_MARGIN+PF_CONTENT_W-10,y+19)==PF_COLOR_FOCUS,"focused row fill");
    CHECK(px(PF_MARGIN-1,y+19)==PF_COLOR_BG&&px(PF_MARGIN+PF_CONTENT_W,y+19)==PF_COLOR_BG,"row stays inside margins");
    CHECK(px(PF_MARGIN,y)==PF_COLOR_BG,"row corner is rounded");
    pf_list_row(&surf,3,0);
    CHECK(px(PF_MARGIN+10,pf_list_row_y(3)+19)==PF_COLOR_SURFACE,"unfocused row fill");

    struct { uint32_t start,count; pf_action a; uint32_t want; int handled; } mv[]={
        {0,10,PF_UP,0,1},{0,10,PF_DOWN,1,1},{9,10,PF_DOWN,9,1},{3,10,PF_LEFT,0,1},{8,10,PF_LEFT,1,1},
        {0,10,PF_RIGHT,7,1},{2,10,PF_RIGHT,9,1},{9,10,PF_RIGHT,9,1},{0,1,PF_RIGHT,0,1},{0,15,PF_RIGHT,7,1},
        {7,15,PF_RIGHT,14,1},{7,23,PF_RIGHT,14,1},{14,23,PF_RIGHT,21,1},{21,23,PF_RIGHT,22,1},
        {4,10,PF_ACCEPT,4,0},{4,10,PF_BACK,4,0},{0,0,PF_DOWN,0,0},{50,10,PF_UP,8,1}};
    for(size_t i=0;i<sizeof mv/sizeof mv[0];i++){
        uint32_t idx=mv[i].start;
        int h=pf_list_move(&idx,mv[i].count,mv[i].a);
        CHECK(idx==mv[i].want&&h==mv[i].handled,"move case %zu (%u/%u %s): got %u handled %d",i,
              (unsigned)mv[i].start,(unsigned)mv[i].count,pf_action_name(mv[i].a),(unsigned)idx,h);
    }
    CHECK(pf_list_page_move(UINT32_MAX - 4, UINT32_MAX, 1) == UINT32_MAX - 1,
          "last partial page at UINT32_MAX rows");
    CHECK(pf_list_page_move(UINT32_MAX, 12, -1) == 4, "clamp stale index before paging");
    CHECK(pf_list_move(NULL,5,PF_UP)==0,"NULL index");
    CHECK(pf_list_page_start(0)==0&&pf_list_page_start(6)==0&&pf_list_page_start(7)==7&&pf_list_page_start(22)==21,"page start");
}

static void test_footer_header_theme(void){
    clear();
    pf_footer(&surf,"SELECT",1,PF_COLOR_APPLICATIONS,NULL);
    CHECK(px(PF_MARGIN+100,PF_FOOTER_RULE_Y)==PF_COLOR_BORDER,"footer rule");
    CHECK(px(26,453)==PF_COLOR_APPLICATIONS,"enabled A badge uses the accent");
    CHECK(col_with(400,PF_SCREEN_W,445,460,PF_COLOR_MUTED,0)==-1,"no reason drawn when NULL");
    clear();
    pf_footer(&surf,"PLAY",0,PF_COLOR_GAMING,"WHY");
    CHECK(px(26,453)==PF_COLOR_BORDER,"disabled A badge is muted");
    CHECK(col_with(400,PF_SCREEN_W,450,457,PF_COLOR_MUTED,1)==PF_SCREEN_W-PF_MARGIN-2,"reason right-aligned to the margin");
    clear();
    pf_header(&surf,"VERYLONGSTATUS");
    CHECK(col_with(520+96,PF_SCREEN_W,31,45,PF_COLOR_MUTED,0)==-1,"header status stays inside its pill");
    CHECK(px(PF_MARGIN+18,PF_HEADER_Y+2)==PF_COLOR_GAMING,"header badge");
    clear();
    pf_list_hint(&surf,8,15,"EMPTY");
    CHECK(col_with(300,PF_SCREEN_W,PF_LIST_HINT_Y,PF_LIST_HINT_Y+7,PF_COLOR_MUTED,1)==PF_SCREEN_W-PF_MARGIN-2,"page indicator right-aligned");
    const uint32_t want[]={PF_COLOR_GAMING,PF_COLOR_APPLICATIONS,PF_COLOR_DEVELOPER,PF_COLOR_CONNECTED};
    for(unsigned m=0;m<PF_MODE_COUNT;m++) CHECK(pf_mode_accent(m)==want[m],"accent %u",m);
    CHECK(pf_mode_accent(99)==PF_COLOR_GAMING,"out-of-range accent");
    CHECK(strcmp(pf_action_name(PF_ACCEPT),"accept")==0&&strcmp(pf_action_name((pf_action)42),"unknown")==0,"action names");
}

/* Q05 review: limits below the ellipsis width, extreme positions and sizes must stay
 * inside their contract and free of undefined behavior (run under UBSan). */
static void test_edges(void){
    for(unsigned cells=0;cells<=3;cells++){
        clear();
        pf_text_draw_fit(&surf,10,10,"ABCDEFGHIJ",1,PF_COLOR_TEXT,cells);
        int right=col_with(0,PF_SCREEN_W,10,17,PF_COLOR_TEXT,1);
        int allowed=cells?10+(int)cells*PF_TEXT_ADVANCE-1:9;
        CHECK(right<=allowed,"fit %u cells drew up to x=%d (allowed %d)",cells,right,allowed);
        CHECK(cells==0?right==-1:right>=10,"fit %u cells drew nothing or something unexpected",cells);
    }
    clear();
    pf_text_draw(&surf,INT_MAX,10,"AB",2,PF_COLOR_TEXT);
    pf_text_draw(&surf,INT_MIN,10,"AB",2,PF_COLOR_TEXT);
    pf_text_draw(&surf,10,INT_MAX,"AB",2,PF_COLOR_TEXT);
    pf_text_draw(&surf,10,INT_MIN,"AB",2,PF_COLOR_TEXT);
    pf_text_draw_right(&surf,INT_MIN,10,"AB",3,PF_COLOR_TEXT);
    pf_text_draw_right(&surf,INT_MAX,10,"AB",3,PF_COLOR_TEXT);
    pf_text_draw(&surf,10,10,"AB",INT_MAX,PF_COLOR_TEXT);
    pf_text_draw(&surf,10,10,"AB",0,PF_COLOR_TEXT);
    pf_text_draw(&surf,10,10,"AB",-3,PF_COLOR_TEXT);
    pf_round_rect(&surf,0,0,100000,100000,50000,PF_COLOR_TEXT);
    pf_round_rect(&surf,INT_MAX,INT_MAX,INT_MAX,INT_MAX,INT_MAX,PF_COLOR_TEXT);
    pf_round_rect(&surf,INT_MIN,INT_MIN,INT_MAX,INT_MAX,-5,PF_COLOR_TEXT);
    clear();
    pf_round_rect(&surf,100,100,40,10,30,PF_COLOR_TEXT); /* radius clamps to 5 */
    CHECK(px(120,100)==PF_COLOR_TEXT&&px(120,109)==PF_COLOR_TEXT&&px(100,105)==PF_COLOR_TEXT,"clamped radius keeps the rectangle filled");
    pf_text_draw_fit(&surf,0,0,"AB",1,PF_COLOR_TEXT,2);
    clear();
    pf_list_hint(&surf,0,UINT32_MAX,NULL); /* "PAGE 1 OF 613566757", not a wrapped "OF 0" */
    CHECK(col_with(300,PF_SCREEN_W,PF_LIST_HINT_Y,PF_LIST_HINT_Y+7,PF_COLOR_MUTED,0)==PF_SCREEN_W-PF_MARGIN-19*PF_TEXT_ADVANCE,
          "page count for UINT32_MAX rows");
}

int main(void){
    test_utf8();
    test_glyphs();
    test_text_layout();
    test_list();
    test_footer_header_theme();
    test_edges();
    printf("ui-test: %d failure(s)\n",failures);
    return failures?1:0;
}
