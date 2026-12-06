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
static uint32_t search_query_cases, search_navigation_cases;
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
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1); /* first game, after TOOLS */
    press(&s,"U");CHECK(s.game_index==0); /* TOOLS */
    press(&s,"D");CHECK(s.game_index==1);
    press(&s,"R");CHECK(s.game_index==8);
    press(&s,"R");CHECK(s.game_index==15);
    press(&s,"R");CHECK(s.game_index==15); /* arcade: 15 games + TOOLS */
    press(&s,"D");CHECK(s.game_index==15);
    press(&s,"L");CHECK(s.game_index==8);
    press(&s,"L");CHECK(s.game_index==1);
    press(&s,"L");CHECK(s.game_index==1); /* never page backward onto TOOLS */
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1); /* Play stays disabled */
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==0);
    press(&s,"RA");CHECK(s.platform==7&&s.game_index==1); /* NES: 7 */
    press(&s,"R");CHECK(s.game_index==7);
    press(&s,"R");CHECK(s.game_index==7);
    press(&s,"L");CHECK(s.game_index==1);
    press(&s,"BDDDDDA");CHECK(s.platform==12&&pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1); /* SNES: 8 */
    press(&s,"R");CHECK(s.game_index==8);
    press(&s,"R");CHECK(s.game_index==8);
    press(&s,"U");CHECK(s.game_index==7);
    press(&s,"L");CHECK(s.game_index==1);
    press(&s,"BUUA");CHECK(s.platform==10&&s.game_index==1); /* PS1: 1 */
    press(&s,"DRLU");CHECK(s.game_index==0); /* UP reaches TOOLS */
    press(&s,"BLDA");CHECK(s.platform==4&&s.game_index==1); /* GBA: 23 */
    press(&s,"RRR");CHECK(s.game_index==22);
    press(&s,"R");CHECK(s.game_index==23);
    press(&s,"DD");CHECK(s.game_index==23);
    /* Back stack preserves parent selection at every level. */
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"A");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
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
    press(&s,"U");CHECK(s.game_index==22);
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
    s.catalog=&c; press(&s,"ADDDDA");CHECK(s.platform==4&&s.game_index==1);
    /* The tools row shifts game positions; page 3 still contains the long title at record 20. */
    press(&s,"RRDDDDDD");CHECK(s.game_index==21);
    draw(&s);
    int y=row_y(21)+5;
    CHECK(rightmost(24,640,y,y+14,TEXT)<=603&&rightmost(24,640,y,y+14,TEXT)>590);
    for(int k=0;k<3;k++){
        int x=34+(44+k)*12;
        CHECK(px(x+2,y+10)==TEXT&&count_color(x,x+10,y,y+10,TEXT)==0);
    }
    for(uint32_t r=21;r<24;r++) CHECK(rightmost(24,640,row_y(r)+5,row_y(r)+19,TEXT)<=603);
    /* Final GBA page: punctuation and the visible fallback for CJK. */
    press(&s,"R");CHECK(s.game_index==23);
    draw(&s);
    y=row_y(22)+5; /* title with apostrophe and question mark */
    CHECK(count_color(34+3*12,34+4*12,y,y+14,TEXT)>0);
    CHECK(count_color(34+10*12,34+11*12,y,y+14,TEXT)>0);
    CHECK(count_color(34+12*12,34+13*12,y,y+14,TEXT)>0);
    y=row_y(23)+5;
    for(int k=0;k<3;k++){
        int x=34+k*12;
        CHECK(px(x,y)==TEXT&&px(x+9,y+13)==TEXT&&px(x+4,y+6)!=TEXT);
    }
    CHECK(count_color(34+3*12,34+4*12,y,y+14,TEXT)==0);
    CHECK(count_color(34+4*12,34+5*12,y,y+14,TEXT)>0);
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
    s.catalog=&c; press(&s,"AA");CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    s.first[0]=c.count;
    draw(&s);
    CHECK(count_color(34,300,row_y(1)+5,row_y(1)+19,MUTED)>0);
    CHECK(count_color(34,616,row_y(1)+5,row_y(1)+19,TEXT)==0);
    s.first[0]=15; /* records of another platform */
    draw(&s);
    CHECK(count_color(34,616,row_y(1)+5,row_y(1)+19,TEXT)==0);
    pf_catalog_close(&c);
}

static const char SEARCH_KEYS[41]="ABCDEFGHIJ""KLMNOPQRST""UVWXYZ0123""456789.-'&";
static void open_search(pf_catalog *c,pf_launcher *s,uint32_t *matches,unsigned platform){
    memset(s,0,sizeof *s);s->catalog=c;s->matches=matches;s->match_capacity=c->count;press(s,"A");
    for(unsigned i=0;i<platform;i++)pf_launcher_input(s,PF_DOWN);
    pf_launcher_input(s,PF_ACCEPT);CHECK(pf_launcher_screen(s)==PF_SCREEN_GAMES&&s->game_index==1);
    pf_launcher_input(s,PF_UP);CHECK(s->game_index==0);pf_launcher_input(s,PF_ACCEPT);
    CHECK(pf_launcher_screen(s)==PF_SCREEN_SEARCH&&s->search_index==0);
}
static int test_key_index(char ch){if(ch==' ')return 40;if(ch>='a'&&ch<='z')ch=(char)(ch-'a'+'A');const char *p=strchr(SEARCH_KEYS,ch);return p?(int)(p-SEARCH_KEYS):-1;}
static void type_query(pf_launcher *s,const char *q){
    for(;*q;q++){int idx=test_key_index(*q);if(idx<0){fprintf(stderr,"invalid test query byte %u\n",(unsigned char)*q);failures++;return;}s->search_index=(uint32_t)idx;pf_launcher_input(s,PF_ACCEPT);}
}
static int reference_match(pf_catalog *c,uint32_t record,unsigned platform,const char *q,int hide){
    pf_game g;char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(c,record,&g)||g.system!=platform)return 0;
    if(hide&&g.rank==PF_RANK_OTHER_LANGUAGE)return 0;
    if(!*q)return 1;
    if(!pf_catalog_string(c,g.title,title,sizeof title))return 0;
    size_t n=strlen(title),m=strlen(q);
    for(size_t i=0;i+m<=n;i++){
        size_t j=0;
        for(;j<m;j++){
            unsigned char a=(unsigned char)title[i+j],b=(unsigned char)q[j];
            if(a>='A'&&a<='Z')a=(unsigned char)(a+('a'-'A'));
            if(b>='A'&&b<='Z')b=(unsigned char)(b+('a'-'A'));
            if(a!=b)break;
        }
        if(j==m)return 1;
    }
    return 0;
}
static void compare_reference(pf_catalog *c,pf_launcher *s,const char *q,int hide){
    uint32_t expected[512],count=0;
    for(uint32_t i=0;i<c->count;i++)if(reference_match(c,i,s->platform,q,hide)){CHECK(count<512);if(count<512)expected[count++]=i;}
    CHECK(s->match_count==count);
    for(uint32_t i=0;i<count&&i<s->match_count;i++)CHECK(s->matches[i]==expected[i]);
}
static void test_search_matching(const char *catalog_name){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,catalog_name);uint32_t *matches=calloc(c.count?c.count:1,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}
    open_search(&c,&s,matches,0);
    char queries[512][33];size_t nq=0;
    for(uint32_t i=0;i<c.count;i++){pf_game g;char title[PF_CATALOG_MAX_STRING+1];if(!pf_catalog_get(&c,i,&g)||g.system!=0||!pf_catalog_string(&c,g.title,title,sizeof title))continue;
        size_t length=strlen(title);for(size_t start=0;start<length&&nq<500;start++)for(size_t n=1;n<=3&&start+n<=length&&nq<500;n++){char q[4];memcpy(q,title+start,n);q[n]='\0';int valid=1;for(size_t z=0;z<n;z++)if(test_key_index(q[z])<0||(z==0&&q[z]==' ')||(z&&q[z]==' '&&q[z-1]==' '))valid=0;if(!valid)continue;int seen=0;for(size_t k=0;k<nq;k++)if(!strcmp(queries[k],q)){seen=1;break;}if(!seen)strcpy(queries[nq++],q);}}
    static const char *extra[]={"a","AL","alp","TEST","SPACE","PUNCT","-","'","&","NO MATCH","CAF","ZZZ"};
    for(size_t i=0;i<sizeof extra/sizeof extra[0]&&nq<448;i++){int seen=0;for(size_t k=0;k<nq;k++)if(!strcmp(queries[k],extra[i]))seen=1;if(!seen)strcpy(queries[nq++],extra[i]);}
    uint32_t seed=0x08a5eedu;for(unsigned r=0;r<64&&nq<512;r++){seed=seed*1664525u+1013904223u;unsigned length=1+seed%3;char q[4];for(unsigned z=0;z<length;z++){seed=seed*1664525u+1013904223u;q[z]=SEARCH_KEYS[seed%36];}q[length]='\0';int seen=0;for(size_t k=0;k<nq;k++)if(!strcmp(queries[k],q))seen=1;if(!seen)strcpy(queries[nq++],q);}
    search_query_cases+=(uint32_t)(nq*2+1);
    for(size_t i=0;i<nq;i++)for(int hide=0;hide<2;hide++){s.search_index=42;pf_launcher_input(&s,PF_ACCEPT);if(s.hide_other_languages!=hide){s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);}type_query(&s,queries[i]);compare_reference(&c,&s,queries[i],hide);}
    s.search_index=42;pf_launcher_input(&s,PF_ACCEPT);if(s.hide_other_languages){s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);}compare_reference(&c,&s,"",0);
    if(!strcmp(catalog_name,"search-many.pfc")){CHECK(c.count==144&&s.match_count==144);s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.hide_other_languages&&s.match_count==108);compare_reference(&c,&s,"",1);}
    free(matches);pf_catalog_close(&c);
}
static uint32_t down_target(uint32_t idx){
    static const uint32_t map[]={40,40,40,41,41,42,42,43,43,43};
    if(idx<40){unsigned row=idx/10,c=idx%10;if(row<3)return (row+1)*10+c;return map[c];}
    return 44;
}
static void test_search_navigation(void){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,"browser.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}open_search(&c,&s,matches,0);
    for(uint32_t pos=0;pos<=44;pos++)for(unsigned remembered=0;remembered<10;remembered++)for(unsigned a=0;a<4;a++){
        s.search_index=pos;s.remembered_col=remembered;pf_action action=(pf_action)a;uint32_t expected=pos;unsigned row=pos<40?pos/10:pos<44?4:5,col=pos<40?pos%10:0;
        if(pos<40){if(action==PF_UP){if(row)expected=pos-10;}else if(action==PF_DOWN)expected=down_target(pos);else if(action==PF_LEFT){if(col)expected=pos-1;}else if(action==PF_RIGHT){if(col<9)expected=pos+1;}}
        else if(pos<44){if(action==PF_LEFT&&pos>40)expected=pos-1;else if(action==PF_RIGHT&&pos<43)expected=pos+1;else if(action==PF_DOWN)expected=44;else if(action==PF_UP)expected=30+remembered;}
        else if(action==PF_UP){static const uint32_t map[]={40,40,40,41,41,42,42,43,43,43};expected=map[remembered];}
        (void)row;search_navigation_cases++;pf_launcher_input(&s,action);CHECK(s.search_index==expected);
    }
    /* A/B semantics are checked at every focus position, not only representative keys. */
    for(uint32_t pos=0;pos<=44;pos++){pf_launcher f=s;f.search_index=pos;f.query_length=0;f.query[0]='\0';f.hide_other_languages=0;search_navigation_cases++;pf_launcher_input(&f,PF_ACCEPT);if(pos==43){CHECK(f.opened==2&&f.game_index==1);search_navigation_cases++;pf_launcher_input(&f,PF_BACK);CHECK(f.opened==1);}else{CHECK(f.opened==3);if(pos<40)CHECK(f.query_length==1&&f.query[0]==SEARCH_KEYS[pos]);else if(pos==44)CHECK(f.hide_other_languages==1);else CHECK(f.query_length==0);search_navigation_cases++;pf_launcher_input(&f,PF_BACK);CHECK(f.opened==2&&f.game_index==(f.match_count?1:0));}}
    /* Invalid positions normalize before any action. */
    s.search_index=UINT32_MAX;pf_launcher_input(&s,PF_LEFT);CHECK(s.search_index==44);
    free(matches);pf_catalog_close(&c);
}
static void test_search_edit_and_scope(void){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,"browser.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}open_search(&c,&s,matches,0);
    s.search_index=0;memset(s.query,'A',31);s.query_length=31;s.query[31]='\0';pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==32&&s.query[32]=='\0');pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==32&&s.query[32]=='\0');
    s.search_index=40;s.query_length=31;s.query[31]='A';s.query[32]='\0';pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==32&&s.query[31]==' ');pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==32);
    s.search_index=40;s.query_length=0;s.query[0]='\0';pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==0); /* no leading space */
    s.query[0]='A';s.query[1]=' ';s.query[2]='\0';s.query_length=2;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==2); /* no double space */
    s.search_index=41;s.query_length=0;s.query[0]='\0';pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==0); /* delete empty */
    type_query(&s,"ABC");s.search_index=41;pf_launcher_input(&s,PF_ACCEPT);CHECK(!strcmp(s.query,"AB"));s.search_index=42;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.query_length==0&&s.query[0]=='\0');
    s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.hide_other_languages==1);pf_launcher_input(&s,PF_ACCEPT);CHECK(s.hide_other_languages==0);
    type_query(&s,"ALP");pf_launcher done=s,back=s;done.search_index=43;pf_launcher_input(&done,PF_ACCEPT);pf_launcher_input(&back,PF_BACK);CHECK(done.opened==2&&back.opened==2&&done.game_index==back.game_index&&done.query_length==back.query_length&&!strcmp(done.query,back.query)&&done.hide_other_languages==back.hide_other_languages);
    s.search_index=43;pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&!strcmp(s.query,"ALP")&&s.game_index==(s.match_count?1:0));
    pf_launcher_input(&s,PF_UP);CHECK(s.game_index==0);pf_launcher_input(&s,PF_ACCEPT);s.search_index=42;pf_launcher_input(&s,PF_ACCEPT);type_query(&s,"B");s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);pf_launcher_input(&s,PF_BACK);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&!strcmp(s.query,"B")&&s.hide_other_languages);s.search_index=43;s.remembered_col=8;pf_launcher_input(&s,PF_BACK);CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.query_length==0&&!s.hide_other_languages&&s.search_index==0&&s.remembered_col==0);
    pf_launcher_input(&s,PF_RIGHT);CHECK(s.platform==7);pf_launcher_input(&s,PF_ACCEPT);CHECK(s.platform==7&&s.query_length==0&&!s.hide_other_languages);
    free(matches);pf_catalog_close(&c);
}
static void test_no_match_return_focus(void){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,"browser.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}open_search(&c,&s,matches,0);type_query(&s,"ZZZ");CHECK(s.match_count==0);pf_launcher done=s,back=s;done.search_index=43;pf_launcher_input(&done,PF_ACCEPT);pf_launcher_input(&back,PF_BACK);CHECK(done.opened==2&&back.opened==2&&done.game_index==0&&back.game_index==0&&done.match_count==0&&back.match_count==0);free(matches);pf_catalog_close(&c);
}
static void test_filtered_paging(void){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,"search-many.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}open_search(&c,&s,matches,0);
    type_query(&s,"ALPHA");CHECK(s.match_count==40);s.search_index=43;pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1&&s.match_count==40);
    pf_launcher_input(&s,PF_RIGHT);CHECK(s.game_index==8);pf_launcher_input(&s,PF_RIGHT);CHECK(s.game_index==15);pf_launcher_input(&s,PF_RIGHT);CHECK(s.game_index==22);pf_launcher_input(&s,PF_LEFT);CHECK(s.game_index==15);pf_launcher_input(&s,PF_UP);CHECK(s.game_index==14);
    s.game_index=0;pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_SEARCH);s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.hide_other_languages&&s.match_count==30);s.search_index=43;pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);pf_launcher_input(&s,PF_RIGHT);CHECK(s.game_index==8);
    free(matches);pf_catalog_close(&c);
}
static void test_search_buffer_and_empty(void){
    pf_catalog c;pf_launcher s={0};open_catalog(&c,"browser.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}open_search(&c,&s,matches,0);pf_launcher_input(&s,PF_BACK);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES);s.matches=NULL;s.match_capacity=0;s.game_index=0;draw(&s);CHECK(count_color(400,616,450,457,MUTED)>0);CHECK(px(26,453)==BORDER);pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES);
    uint32_t *small=calloc(1,sizeof *small);CHECK(small!=NULL);s.matches=small;s.match_capacity=1;draw(&s);CHECK(count_color(400,616,450,457,MUTED)>0);CHECK(px(26,453)==BORDER);pf_launcher_input(&s,PF_ACCEPT);CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES);
    free(small);free(matches);pf_catalog_close(&c);
}
static uint32_t fuzz_rng=0x5a17c9e3u;
static uint32_t fuzz_next(void){fuzz_rng^=fuzz_rng<<13;fuzz_rng^=fuzz_rng>>17;fuzz_rng^=fuzz_rng<<5;return fuzz_rng;}
static void test_normalize_fuzz(void){
    pf_catalog c;open_catalog(&c,"browser.pfc");uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}pf_launcher base={0};base.catalog=&c;base.matches=matches;base.match_capacity=c.count;press(&base,"A");
    uint32_t pixel=0;pf_surface tiny={&pixel,1,1,1};
    for(unsigned n=0;n<2000;n++){pf_launcher f=base;f.platform=fuzz_next();f.opened=(int)fuzz_next();f.game_index=fuzz_next();f.query_length=fuzz_next();f.match_count=fuzz_next();f.search_index=fuzz_next();f.remembered_col=fuzz_next();f.hide_other_languages=(int)fuzz_next();f.match_capacity=fuzz_next()%(c.count+1);if(fuzz_next()&1)f.matches=NULL;for(unsigned i=0;i<33;i++)f.query[i]=(char)fuzz_next();for(unsigned a=0;a<PF_ACTION_COUNT;a++)pf_launcher_input(&f,(pf_action)a);pf_launcher_input(&f,(pf_action)99);pf_launcher_draw(&tiny,&f);CHECK(f.query_length<=32&&f.query[f.query_length]=='\0');CHECK(f.search_index<=44&&f.remembered_col<=9);CHECK((f.hide_other_languages==0||f.hide_other_languages==1)&&f.match_count<=f.match_capacity);}
    free(matches);pf_catalog_close(&c);
}

static void test_unreadable_search_semantics(void){
    char src[1024],dst[1024];snprintf(src,sizeof src,"%s/catalog/search-many.pfc",fixtures);snprintf(dst,sizeof dst,"build/launcher-unreadable.pfc");
    FILE *in=fopen(src,"rb"),*out=fopen(dst,"wb");CHECK(in&&out);if(!in||!out){if(in)fclose(in);if(out)fclose(out);return;}
    int ch;while((ch=fgetc(in))!=EOF)if(fputc(ch,out)==EOF){CHECK(0);break;}fclose(in);CHECK(fclose(out)==0);
    pf_catalog c={0};CHECK(pf_catalog_open(&c,dst));uint32_t *matches=calloc(c.count,sizeof *matches);CHECK(matches!=NULL);if(!matches){pf_catalog_close(&c);return;}pf_launcher s={0};open_search(&c,&s,matches,0);
    FILE *rw=fopen(dst,"r+b");CHECK(rw!=NULL);if(rw){CHECK(fseek(rw,20,SEEK_SET)==0);const unsigned char invalid_rank[4]={4,0,0,0};CHECK(fwrite(invalid_rank,1,4,rw)==4);CHECK(fflush(rw)==0);fclose(rw);}fclose(c.file);c.file=fopen(dst,"rb");CHECK(c.file!=NULL);
    s.search_index=44;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.hide_other_languages&&s.match_count==108&&s.matches[0]==0); /* unreadable record is not filtered */
    type_query(&s,"ZZZ");CHECK(s.match_count==0); /* unreadable record never matches a query */
    s.search_index=42;pf_launcher_input(&s,PF_ACCEPT); /* empty query, retain language filter */
    rw=fopen(dst,"r+b");CHECK(rw!=NULL);if(rw){CHECK(fseek(rw,20,SEEK_SET)==0);const unsigned char valid_rank[4]={0,0,0,0};CHECK(fwrite(valid_rank,1,4,rw)==4);CHECK(fflush(rw)==0);fclose(rw);}fclose(c.file);c.file=fopen(dst,"rb");CHECK(c.file!=NULL);
    uint32_t unreadable_string=UINT32_MAX;char title[PF_CATALOG_MAX_STRING+1];
    for(uint32_t i=0;i<c.count;i++){pf_game g;if(pf_catalog_get(&c,i,&g)&&g.system==0&&g.rank==PF_RANK_OTHER_LANGUAGE&&pf_catalog_string(&c,g.title,title,sizeof title)&&strlen(title)==PF_CATALOG_MAX_STRING){unreadable_string=i;break;}}
    CHECK(unreadable_string!=UINT32_MAX);
    if(unreadable_string!=UINT32_MAX){pf_game g;CHECK(pf_catalog_get(&c,unreadable_string,&g));rw=fopen(dst,"r+b");CHECK(rw!=NULL);if(rw){long terminator=(long)c.pool+(long)g.title+(long)PF_CATALOG_MAX_STRING;CHECK(fseek(rw,terminator,SEEK_SET)==0);CHECK(fputc('Q',rw)=='Q');CHECK(fflush(rw)==0);fclose(rw);}fclose(c.file);c.file=fopen(dst,"rb");CHECK(c.file!=NULL);s.search_index=42;pf_launcher_input(&s,PF_ACCEPT);CHECK(s.match_count==109);int found=0;for(uint32_t i=0;i<s.match_count;i++)found|=s.matches[i]==unreadable_string;CHECK(found);}
    free(matches);pf_catalog_close(&c);
}

/* Frame hashes freeze the rendered pixels of representative states (Q05 extracts
 * shared widgets "without changing visual behavior"; this is that gate). */
static uint32_t frame_hash(const char *catalog,const char *actions){
    pf_catalog c={0}; pf_launcher s={0};
    if(strcmp(catalog,"-")){open_catalog(&c,catalog);s.catalog=&c;if(c.count){s.matches=calloc(c.count,sizeof *s.matches);if(s.matches)s.match_capacity=c.count;}}
    if(strcmp(actions,"-"))press(&s,actions);
    draw(&s);
    free(s.matches);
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
    test_search_matching("golden.pfc");
    test_search_matching("search-many.pfc");
    test_search_navigation();
    test_search_edit_and_scope();
    test_no_match_return_focus();
    test_filtered_paging();
    test_search_buffer_and_empty();
    test_normalize_fuzz();
    test_unreadable_search_semantics();
    test_frames(0);
    CHECK(checks_frames>=12);
    printf("launcher-search-coverage: query/filter cases=%lu keyboard/action cases=%lu normalize fuzz iterations=2000\n",(unsigned long)search_query_cases,(unsigned long)search_navigation_cases);
    printf("launcher-test: %d failure(s), %d frame hash(es)\n",failures,checks_frames);
    return failures?1:0;
}