/* Launcher regression tests (Q03). Usage: launcher-test FIXTURE_DIR
 *        launcher-test --print-frames FIXTURE_DIR   (prints frames.txt lines)
 * FIXTURE_DIR is tests/fixtures; catalogs come from FIXTURE_DIR/catalog and frame
 * hashes from FIXTURE_DIR/launcher/frames.txt. All catalogs are synthetic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_launcher.h"

#define W 640
#define H 480
#define TEXT 0xf1f5f2u
#define MUTED 0x91aa9au
#define BG 0x101713u
#define BORDER 0x34463bu
#define GREEN 0x71f5a1u
#define CHECK(cond) do{ if(!(cond)){ fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#cond); failures++; } }while(0)

static int failures, checks_frames;
static const char *fixtures;
static uint32_t pixels[W*H];
static pf_surface surface={pixels,W,H,W};

static void open_catalog(pf_catalog *c,const char *name){
    char path[1024];
    snprintf(path,sizeof path,"%s/catalog/%s",fixtures,name);
    pf_catalog_status st=pf_catalog_open_status(c,path);
    if(st!=PF_CATALOG_OK){fprintf(stderr,"cannot open %s: %s\n",path,pf_catalog_status_name(st));exit(2);}
}
static void press(pf_launcher *s,const char *keys){
    for(;*keys;keys++){
        const char *map="UDLRAB", *hit=strchr(map,*keys);
        if(!hit){fprintf(stderr,"bad action %c\n",*keys);exit(2);}
        pf_launcher_input(s,(pf_action)(hit-map));
    }
}
static void draw(const pf_launcher *s){ pf_launcher_draw(&surface,s); }
static uint32_t px(int x,int y){ return pixels[y*W+x]; }
static int rightmost(int x0,int x1,int y0,int y1,uint32_t color){
    int best=-1;
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) if(px(x,y)==color&&x>best)best=x;
    return best;
}
static int leftmost(int x0,int x1,int y0,int y1,uint32_t color){
    for(int x=x0;x<x1;x++) for(int y=y0;y<y1;y++) if(px(x,y)==color)return x;
    return -1;
}
static int count_color(int x0,int x1,int y0,int y1,uint32_t color){
    int n=0;
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) n+=px(x,y)==color;
    return n;
}
static int row_y(uint32_t index){ return 120+(int)(index%PF_LAUNCHER_PAGE_ROWS)*42; }

static void test_home(void){
    pf_launcher s={0};
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
    press(&s,"L");CHECK(s.selected==0);
    press(&s,"U");CHECK(s.selected==0);
    press(&s,"R");CHECK(s.selected==1);
    press(&s,"R");CHECK(s.selected==1);
    press(&s,"D");CHECK(s.selected==3);
    press(&s,"D");CHECK(s.selected==3);
    press(&s,"A");CHECK(s.opened&&pf_launcher_screen(&s)==PF_SCREEN_MODE);
    press(&s,"LRUDA");CHECK(s.selected==3&&pf_launcher_screen(&s)==PF_SCREEN_MODE);
    press(&s,"B");CHECK(!s.opened&&s.selected==3);
    press(&s,"B");CHECK(!s.opened&&s.selected==3);
    press(&s,"U");CHECK(s.selected==1);
    press(&s,"L");CHECK(s.selected==0);
    /* Gaming without a catalog is a truthful mode screen, A disabled. */
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_MODE);
    draw(&s);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    draw(&s);CHECK(px(26,453)==GREEN);
}

static void expect_counts(const pf_launcher *s,const pf_catalog *c,const uint32_t *want){
    uint32_t total=0;
    for(unsigned i=0;i<PF_CATALOG_SYSTEM_COUNT;i++){
        CHECK(s->counts[i]==want[i]);
        total+=s->counts[i];
    }
    CHECK(total==c->count);
    /* Independent walk: every record in [first, first+count) belongs to the platform. */
    for(unsigned i=0;i<PF_CATALOG_SYSTEM_COUNT;i++)
        for(uint32_t k=0;k<s->counts[i];k++){
            pf_game g;
            CHECK(pf_catalog_get((pf_catalog *)c,s->first[i]+k,&g)&&g.system==i);
        }
}

static void test_counts(void){
    static const uint32_t golden[PF_CATALOG_SYSTEM_COUNT]={2,1,1,1,4,1,1,1,1,1,1,1,3,1};
    static const uint32_t browser[PF_CATALOG_SYSTEM_COUNT]={15,0,0,0,23,0,0,7,0,0,1,0,8,0};
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"golden.pfc");
    s.catalog=&c; press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS);
    expect_counts(&s,&c,golden);
    pf_catalog_close(&c);
    memset(&s,0,sizeof s);
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    expect_counts(&s,&c,browser);
    pf_catalog_close(&c);
}

static void test_platform_navigation(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    press(&s,"U");CHECK(s.platform==0);
    press(&s,"DDDDDDDDDDDDDDDDDDDD");CHECK(s.platform==13);
    press(&s,"L");CHECK(s.platform==6);
    press(&s,"L");CHECK(s.platform==0);
    press(&s,"R");CHECK(s.platform==7);
    press(&s,"R");CHECK(s.platform==13);
    press(&s,"LLDDDDDD");CHECK(s.platform==6);
    press(&s,"R");CHECK(s.platform==13);
    press(&s,"LLDDD");CHECK(s.platform==3);
    press(&s,"R");CHECK(s.platform==10);
    /* Empty platform: A stays put and the footer explains why. */
    press(&s,"LLD");CHECK(s.platform==1);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==1);
    draw(&s);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    press(&s,"U");draw(&s);
    CHECK(px(26,453)==GREEN);
    CHECK(count_color(400,616,450,457,MUTED)==0);
    pf_catalog_close(&c);
}

static void test_game_navigation(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==0);  /* arcade: 15 */
    press(&s,"U");CHECK(s.game_index==0);
    press(&s,"R");CHECK(s.game_index==7);
    press(&s,"R");CHECK(s.game_index==14);
    press(&s,"R");CHECK(s.game_index==14);
    press(&s,"D");CHECK(s.game_index==14);
    press(&s,"L");CHECK(s.game_index==7);
    press(&s,"L");CHECK(s.game_index==0);
    press(&s,"L");CHECK(s.game_index==0);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==0); /* no Play yet */
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==0);
    press(&s,"RA");CHECK(s.platform==7&&s.game_index==0);                        /* nes: 7 */
    press(&s,"R");CHECK(s.game_index==6);
    press(&s,"R");CHECK(s.game_index==6);
    press(&s,"L");CHECK(s.game_index==0);
    press(&s,"BDDDDDA");CHECK(s.platform==12&&pf_launcher_screen(&s)==PF_SCREEN_GAMES); /* snes: 8 */
    press(&s,"R");CHECK(s.game_index==7);
    press(&s,"R");CHECK(s.game_index==7);
    press(&s,"U");CHECK(s.game_index==6);
    press(&s,"L");CHECK(s.game_index==0);
    press(&s,"BUUA");CHECK(s.platform==10&&s.game_index==0);                       /* ps1: 1 */
    press(&s,"DRLU");CHECK(s.game_index==0);
    press(&s,"BLDA");CHECK(s.platform==4);                                        /* gba: 23 */
    press(&s,"RRR");CHECK(s.game_index==21);
    press(&s,"R");CHECK(s.game_index==22);
    press(&s,"DD");CHECK(s.game_index==22);
    /* Back stack preserves parent selection at every level. */
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==0);
    pf_catalog_close(&c);
}

static void test_bounds(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    /* Out-of-range platform and game index: drawn and handled without overrun. */
    s.opened=2; s.platform=99; s.game_index=999999;
    draw(&s);
    press(&s,"U");CHECK(s.platform==12&&pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS);  /* 13 is empty */
    s.opened=2; s.platform=4; s.game_index=500;
    draw(&s);
    press(&s,"U");CHECK(s.game_index==21);
    s.opened=7; press(&s,"D");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==2);
    s.opened=-3; draw(&s); CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
    /* selected > 3 is rejected: no input change and no drawing. */
    memset(pixels,0xab,sizeof pixels);
    s.selected=9; s.opened=1;
    press(&s,"ABUDLR"); CHECK(s.selected==9&&s.opened==1);
    draw(&s); CHECK(pixels[0]==0xababababu&&pixels[W*H-1]==0xababababu);
    pf_launcher_input(NULL,PF_ACCEPT); pf_launcher_draw(&surface,NULL);
    CHECK(!strcmp(pf_launcher_screen_name(PF_SCREEN_GAMES),"games")&&!strcmp(pf_launcher_screen_name((pf_screen)9),"unknown"));
    CHECK(!strcmp(pf_launcher_action_name(PF_BACK),"back")&&!strcmp(pf_launcher_action_name((pf_action)9),"unknown"));
    pf_catalog_close(&c);
}

/* Counts are complete, right-aligned to one column and never overlap names. */
static void test_alignment(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    for(int page=0;page<2;page++){
        draw(&s);
        unsigned start=s.platform/PF_LAUNCHER_PAGE_ROWS*PF_LAUNCHER_PAGE_ROWS;
        for(unsigned i=start;i<start+PF_LAUNCHER_PAGE_ROWS&&i<PF_CATALOG_SYSTEM_COUNT;i++){
            int y=row_y(i);
            CHECK(rightmost(24,616,y+10,y+24,MUTED)==601);
            CHECK(leftmost(300,616,y+10,y+24,MUTED)>rightmost(60,616,y+10,y+24,TEXT)+12);
        }
        press(&s,"R");
    }
    /* "1 ROM", not "1 ROMS": ps1 row ends at the same column with one cell less. */
    press(&s,"LDDDD");CHECK(s.platform==10);
    draw(&s);
    CHECK(leftmost(300,616,row_y(10)+10,row_y(10)+24,MUTED)==604-5*12+2); /* "1" starts in column 1 */
    /* Game list header count shares the column. */
    press(&s,"LUUUA");CHECK(s.platform==0&&pf_launcher_screen(&s)==PF_SCREEN_GAMES);
    draw(&s);
    CHECK(rightmost(300,616,88,102,MUTED)==601);
    pf_catalog_close(&c);
}

static void test_titles(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"ADDDDA");CHECK(s.platform==4);
    /* Page 3 (14..20): long title truncated with an ellipsis inside the row. */
    press(&s,"RRDDDDDD");CHECK(s.game_index==20);
    draw(&s);
    int y=row_y(20)+5;
    CHECK(rightmost(24,640,y,y+14,TEXT)<=603&&rightmost(24,640,y,y+14,TEXT)>590);
    for(int k=0;k<3;k++){
        int x=34+(44+k)*12;
        CHECK(px(x+2,y+10)==TEXT&&count_color(x,x+10,y,y+10,TEXT)==0);
    }
    for(uint32_t r=14;r<21;r++) CHECK(rightmost(24,640,row_y(r)+5,row_y(r)+19,TEXT)<=603);
    /* Page 4 (21, 22): punctuation glyphs and the visible fallback for CJK. */
    press(&s,"R");CHECK(s.game_index==22);
    draw(&s);
    y=row_y(21)+5;               /* "Who's Next? (Rev 1)" */
    CHECK(count_color(34+3*12,34+4*12,y,y+14,TEXT)>0);   /* ' */
    CHECK(count_color(34+10*12,34+11*12,y,y+14,TEXT)>0); /* ? */
    CHECK(count_color(34+12*12,34+13*12,y,y+14,TEXT)>0); /* ( */
    y=row_y(22)+5;               /* "星の庭 Deluxe": three fallback boxes, then a space */
    for(int k=0;k<3;k++){
        int x=34+k*12;
        CHECK(px(x,y)==TEXT&&px(x+9,y+13)==TEXT&&px(x+4,y+6)!=TEXT);
    }
    CHECK(count_color(34+3*12,34+4*12,y,y+14,TEXT)==0);
    CHECK(count_color(34+4*12,34+5*12,y,y+14,TEXT)>0);   /* D */
    pf_catalog_close(&c);
}

static void test_empty_catalog(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"empty.pfc");
    s.catalog=&c; press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS);
    for(unsigned i=0;i<PF_CATALOG_SYSTEM_COUNT;i++)CHECK(!s.counts[i]);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS);
    draw(&s);
    /* Gaps between rows stay background: no message drawn across the list. */
    for(int r=0;r<(int)PF_LAUNCHER_PAGE_ROWS-1;r++)
        CHECK(count_color(24,616,row_y((uint32_t)r)+38,row_y((uint32_t)r)+42,BG)==592*4);
    CHECK(count_color(500,616,418,425,MUTED)>0);   /* EMPTY CATALOG hint */
    CHECK(px(26,453)==BORDER);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
    pf_catalog_close(&c);
}

/* Records that fail per-access checks are shown as unreadable, not skipped. */
static void test_unreadable_entry(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"AA");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES);
    s.first[0]=c.count;          /* index range no longer inside the catalog */
    draw(&s);
    for(int r=0;r<(int)PF_LAUNCHER_PAGE_ROWS;r++){
        CHECK(count_color(34,300,row_y((uint32_t)r)+5,row_y((uint32_t)r)+19,MUTED)>0);
        CHECK(count_color(34,616,row_y((uint32_t)r)+5,row_y((uint32_t)r)+19,TEXT)==0);
    }
    s.first[0]=15;               /* records of another platform (gba) */
    draw(&s);
    CHECK(count_color(34,616,row_y(0)+5,row_y(0)+19,TEXT)==0);
    pf_catalog_close(&c);
}

/* Frame hashes freeze the rendered pixels of representative states (Q05 extracts
 * shared widgets "without changing visual behavior"; this is that gate). */
static uint32_t frame_hash(const char *catalog,const char *actions){
    pf_catalog c={0}; pf_launcher s={0};
    if(strcmp(catalog,"-")){open_catalog(&c,catalog);s.catalog=&c;}
    if(strcmp(actions,"-"))press(&s,actions);
    draw(&s);
    pf_catalog_close(&c);
    return pf_surface_hash(&surface);
}
static int test_frames(int print){
    char path[1024], line[256], name[64], catalog[64], actions[64]; unsigned long want;
    snprintf(path,sizeof path,"%s/launcher/frames.txt",fixtures);
    FILE *f=fopen(path,"r");
    if(!f){fprintf(stderr,"cannot open %s\n",path);failures++;return 0;}
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#'||line[0]=='\n'){if(print)fputs(line,stdout);continue;}
        if(sscanf(line,"%63s %63s %63s %lx",name,catalog,actions,&want)!=4){fprintf(stderr,"bad frames line: %s",line);failures++;continue;}
        uint32_t got=frame_hash(catalog,actions);
        if(print){printf("%s %s %s %08lx\n",name,catalog,actions,(unsigned long)got);continue;}
        if(got!=(uint32_t)want){fprintf(stderr,"FAIL frame %s: expected %08lx got %08lx\n",name,want,(unsigned long)got);failures++;}
        checks_frames++;
    }
    fclose(f);
    return 1;
}

int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--print-frames")){fixtures=argv[2];test_frames(1);return failures?1:0;}
    if(argc!=2){fprintf(stderr,"usage: %s FIXTURE_DIR | --print-frames FIXTURE_DIR\n",argv[0]);return 2;}
    fixtures=argv[1];
    test_home();
    test_counts();
    test_platform_navigation();
    test_game_navigation();
    test_bounds();
    test_alignment();
    test_titles();
    test_empty_catalog();
    test_unreadable_entry();
    test_frames(0);
    CHECK(checks_frames>=12);
    printf("launcher-test: %d failure(s), %d frame hash(es)\n",failures,checks_frames);
    return failures?1:0;
}