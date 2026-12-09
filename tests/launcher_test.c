#define _FILE_OFFSET_BITS 64
/* Launcher regression tests (Q03). Usage: launcher-test FIXTURE_DIR
 *        launcher-test --print-frames FIXTURE_DIR   (prints frames.txt lines)
 * FIXTURE_DIR is tests/fixtures; catalogs come from FIXTURE_DIR/catalog and frame
 * hashes from FIXTURE_DIR/launcher/frames.txt. All catalogs are synthetic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_launcher.h"
#include "tools/saved_seed.h"
#include "tools/apps_seed.h"
#include "pf_widgets.h"
#include "pf_text.h"
#include "pf_gaming_state.h"
#include "pf_storage.h"

#define W 640
#define H 480
#define TEXT 0xf1f5f2u
#define MUTED 0x91aa9au
#define BG 0x101713u
#define BORDER 0x34463bu
#define GREEN 0x71f5a1u
#define CHECK(cond) do{ if(!(cond)){ fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#cond); failures++; } }while(0)

static int failures, checks_frames;
static unsigned normalize_draws[3][7];
static unsigned sequence_events[7][PF_ACTION_COUNT];
static uint32_t sequence_steps;
static uint32_t global_match_cases;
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
        if(*keys=='V'){
            s->match_capacity=15;
            continue;
        }
        const char *map="UDLRABYQW", *hit=strchr(map,*keys);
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

static void test_connected_opt_in(void){
    static pf_connected_menu menu;
    pf_launcher s={.selected=PF_MODE_CONNECTED,.connected_menu=&menu};
    press(&s,"ALRUDA");
    CHECK(s.opened&&pf_launcher_screen(&s)==PF_SCREEN_MODE&&menu.page==2);
    draw(&s);
    uint32_t pairing=pf_surface_hash(&surface);
    press(&s,"B");CHECK(s.opened&&menu.page==0);
    press(&s,"DDDA");CHECK(menu.page==5);
    draw(&s);CHECK(pf_surface_hash(&surface)!=pairing);
    press(&s,"B");CHECK(s.opened&&menu.page==0);
    press(&s,"B");CHECK(!s.opened&&s.selected==PF_MODE_CONNECTED);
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
    uint32_t *matches=calloc(c.count,sizeof *matches);
    CHECK(matches!=NULL);
    s.catalog=&c;
    s.matches=matches;
    s.match_capacity=c.count;
    press(&s,"A");
    CHECK(s.platform_index==1&&s.platform==0);
    pf_launcher_input(&s,PF_UP);
    CHECK(s.platform_index==0&&s.platform==0);
    pf_launcher_input(&s,PF_ACCEPT);
    CHECK(s.opened==5&&s.global_scope);
    pf_launcher_input(&s,PF_BACK);
    CHECK(s.opened==4);
    pf_launcher_input(&s,PF_BACK);
    CHECK(s.opened==1&&s.platform_index==0&&s.query_length==0);
    pf_launcher_input(&s,PF_DOWN);
    CHECK(s.platform_index==1&&s.platform==0);
    pf_launcher_input(&s,PF_PAGE_NEXT);
    CHECK(s.platform_index==8&&s.platform==7);
    pf_launcher_input(&s,PF_PAGE_PREV);
    CHECK(s.platform_index==1&&s.platform==0);
    pf_launcher_input(&s,PF_PAGE_PREV);
    CHECK(s.platform_index==1&&s.platform==0);
    for(unsigned i=0;i<13;i++){
        pf_launcher_input(&s,PF_DOWN);
    }
    CHECK(s.platform_index==14&&s.platform==13);
    pf_launcher_input(&s,PF_DOWN);
    CHECK(s.platform_index==14&&s.platform==13);
    s.platform_index=2;
    s.platform=1;
    pf_launcher_input(&s,PF_ACCEPT);
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==1);
    draw(&s);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    s.platform_index=1;
    s.platform=0;
    draw(&s);
    CHECK(px(26,453)==GREEN);
    free(matches);
    pf_catalog_close(&c);
}

static void test_game_navigation(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c; press(&s,"A");
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    press(&s,"U");
    CHECK(s.game_index==0);
    press(&s,"D");
    CHECK(s.game_index==1);
    press(&s,"R");
    CHECK(s.game_index==8);
    press(&s,"R");
    CHECK(s.game_index==15);
    press(&s,"R");
    CHECK(s.game_index==15);
    press(&s,"D");
    CHECK(s.game_index==15);
    press(&s,"L");
    CHECK(s.game_index==8);
    press(&s,"L");
    CHECK(s.game_index==1);
    press(&s,"L");
    CHECK(s.game_index==1);
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_DETAILS&&s.game_index==1);
    press(&s,"B");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    press(&s,"B");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==0);
    press(&s,"RA");
    CHECK(s.platform==7&&s.game_index==1);
    press(&s,"R");
    CHECK(s.game_index==7);
    press(&s,"R");
    CHECK(s.game_index==7);
    press(&s,"L");
    CHECK(s.game_index==1);
    press(&s,"BDDDDDA");
    CHECK(s.platform==12&&pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    press(&s,"R");
    CHECK(s.game_index==8);
    press(&s,"R");
    CHECK(s.game_index==8);
    press(&s,"U");
    CHECK(s.game_index==7);
    press(&s,"L");
    CHECK(s.game_index==1);
    press(&s,"BUUA");
    CHECK(s.platform==10&&s.game_index==1);
    press(&s,"DRLU");
    CHECK(s.game_index==0);
    press(&s,"BLDA");
    CHECK(s.platform==4&&s.game_index==1);
    press(&s,"RRR");
    CHECK(s.game_index==22);
    press(&s,"R");
    CHECK(s.game_index==23);
    press(&s,"DD");
    CHECK(s.game_index==23);
    press(&s,"B");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"B");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"B");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==0);
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_PLATFORMS&&s.platform==4);
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    pf_catalog_close(&c);
}

static void test_new_global_fields_normalization(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    pf_launcher state={0};
    state.catalog=&catalog;
    state.global_query_length=UINT32_MAX;
    state.global_hide_other_languages=-9;
    memset(state.global_query,0xff,sizeof state.global_query);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.global_query_length==PF_LAUNCHER_QUERY_MAX);
    if(state.global_query_length<=PF_LAUNCHER_QUERY_MAX){
        CHECK(state.global_query[state.global_query_length]=='\0');
        for(uint32_t i=0;i<state.global_query_length;i++){
            CHECK(state.global_query[i]==' ');
        }
    }
    CHECK(state.global_hide_other_languages==1);
    pf_launcher invalid={0};
    invalid.selected=1;
    invalid.opened=2;
    invalid.global_parent=1;
    invalid.global_scope=1;
    pf_launcher_input(&invalid,PF_UP);
    CHECK(invalid.opened==1&&!invalid.global_parent&&!invalid.global_scope);
    pf_catalog_close(&catalog);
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
    press(&s,"U");
    CHECK(s.game_index==22);
    s.opened=7; press(&s,"D");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME&&s.selected==2);
    s.opened=-3; draw(&s); CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
    /* selected > 3 is rejected: no input change and no drawing. */
    memset(pixels,0xab,sizeof pixels);
    s.selected=9; s.opened=1;
    press(&s,"ABUDLR"); CHECK(s.selected==9&&s.opened==1);
    draw(&s); CHECK(pixels[0]==0xababababu&&pixels[W*H-1]==0xababababu);
    pf_launcher_input(NULL,PF_ACCEPT); pf_launcher_draw(&surface,NULL);
    CHECK(!strcmp(pf_launcher_screen_name(PF_SCREEN_GAMES),"games"));
    CHECK(!strcmp(pf_launcher_screen_name(PF_SCREEN_DETAILS),"details"));
    CHECK(!strcmp(pf_launcher_screen_name(PF_SCREEN_SEARCH),"search"));
    CHECK(!strcmp(pf_launcher_screen_name((pf_screen)9), "apps"));
    CHECK(!strcmp(pf_launcher_screen_name((pf_screen)10), "app-details"));
    CHECK(!strcmp(pf_launcher_screen_name((pf_screen)11), "apps-error"));
    CHECK(!strcmp(pf_launcher_screen_name((pf_screen)12), "unknown"));
    CHECK(!strcmp(pf_launcher_action_name(PF_BACK),"back")
          &&!strcmp(pf_launcher_action_name((pf_action)9),"unknown"));
    CHECK(!strcmp(pf_action_name(PF_SEARCH),"search")
          &&!strcmp(pf_action_name(PF_PAGE_PREV),"page-prev")
          &&!strcmp(pf_action_name(PF_PAGE_NEXT),"page-next"));
    pf_catalog_close(&c);
}

static void test_platform_left_right_compatibility(void){
    pf_catalog catalog;
    open_catalog(&catalog,"golden.pfc");
    pf_launcher state={0};
    state.catalog=&catalog;
    press(&state,"ADL");
    CHECK(state.platform_index==1&&state.platform==0);
    pf_catalog_close(&catalog);
}

static void test_base_navigation_reference(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    pf_launcher state={0};
    state.catalog=&catalog;
    pf_launcher_input(&state,PF_ACCEPT);
    unsigned platform=0,selected=0;
    uint32_t game=0,seed=0x8c000023u,mismatches=0;
    unsigned screen=PF_SCREEN_PLATFORMS;
    for(unsigned step=0;step<12000;step++){
        seed=seed*1664525u+1013904223u;
        pf_action action=(pf_action)(seed%6u);
        if(screen==PF_SCREEN_PLATFORMS&&platform==0&&action==PF_UP){
            action=PF_DOWN;
        }
        if(screen==PF_SCREEN_GAMES&&game==1&&action==PF_UP){
            action=PF_DOWN;
        }
        if(screen==PF_SCREEN_GAMES&&game==0&&action==PF_ACCEPT){
            action=PF_DOWN;
        }
        if(screen==PF_SCREEN_HOME&&action!=PF_ACCEPT&&action!=PF_BACK){
            action=PF_BACK;
        }
        pf_launcher_input(&state,action);
        if(screen==PF_SCREEN_PLATFORMS){
            uint32_t total=catalog.count;
            if(action==PF_UP&&platform>0){
                platform--;
            }else if(action==PF_DOWN&&platform+1<PF_CATALOG_SYSTEM_COUNT){
                platform++;
            }else if(action==PF_LEFT){
                platform=platform>=PF_LAUNCHER_PAGE_ROWS
                    ?platform-PF_LAUNCHER_PAGE_ROWS:0;
            }else if(action==PF_RIGHT){
                platform=PF_CATALOG_SYSTEM_COUNT-1-platform>PF_LAUNCHER_PAGE_ROWS
                    ?platform+PF_LAUNCHER_PAGE_ROWS:PF_CATALOG_SYSTEM_COUNT-1;
            }else if(action==PF_ACCEPT){
                pf_game item;
                uint32_t count=0;
                for(uint32_t i=0;i<total;i++){
                    if(pf_catalog_get(&catalog,i,&item)&&item.system==platform){
                        count++;
                    }
                }
                if(count){
                    screen=PF_SCREEN_GAMES;
                    game=1;
                }
            }else if(action==PF_BACK){
                screen=PF_SCREEN_HOME;
            }
        }else if(screen==PF_SCREEN_GAMES){
            uint32_t count=0;
            pf_game item;
            for(uint32_t i=0;i<catalog.count;i++){
                if(pf_catalog_get(&catalog,i,&item)&&item.system==platform){
                    count++;
                }
            }
            if(action==PF_UP&&game>0){
                game--;
            }else if(action==PF_DOWN&&game<count){
                game++;
            }else if(action==PF_LEFT&&game>1){
                game=game>PF_LAUNCHER_PAGE_ROWS
                    ?game-PF_LAUNCHER_PAGE_ROWS:1;
            }else if(action==PF_RIGHT&&game<count){
                uint32_t remaining=count-game;
                game+=remaining>PF_LAUNCHER_PAGE_ROWS
                    ?PF_LAUNCHER_PAGE_ROWS:remaining;
            }else if(action==PF_ACCEPT&&game>0){
                screen=PF_SCREEN_DETAILS;
            }else if(action==PF_BACK){
                screen=PF_SCREEN_PLATFORMS;
                game=0;
            }
        }else if(screen==PF_SCREEN_HOME&&action==PF_ACCEPT){
            screen=PF_SCREEN_PLATFORMS;
            selected=0;
        }else if(screen==PF_SCREEN_DETAILS&&action==PF_BACK){
            screen=PF_SCREEN_GAMES;
        }
        if(pf_launcher_screen(&state)!=(pf_screen)screen){
            mismatches++;
        }
        if(state.selected!=selected||state.platform!=platform){
            mismatches++;
        }
        if(state.game_index!=game){
            mismatches++;
        }
    }
    CHECK(mismatches==0);
    printf("launcher-base-navigation: 12000 actions, %lu mismatches\n",
           (unsigned long)mismatches);
    pf_catalog_close(&catalog);
}

static void test_alignment(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    uint32_t *matches=calloc(c.count,sizeof *matches);
    CHECK(matches!=NULL);
    s.catalog=&c;
    s.matches=matches;
    s.match_capacity=c.count;
    press(&s,"A");
    for(unsigned page=0;page<3;page++){
        draw(&s);
        unsigned start=pf_list_page_start(s.platform_index);
        for(unsigned slot=0;slot<PF_LAUNCHER_PAGE_ROWS;slot++){
            unsigned index=start+slot;
            if(!index||index>PF_CATALOG_SYSTEM_COUNT){
                continue;
            }
            int y=row_y(slot);
            CHECK(rightmost(24,608,y+10,y+24,MUTED)==601);
            CHECK(leftmost(300,608,y+10,y+24,MUTED)
                  >rightmost(60,608,y+10,y+24,TEXT)+12);
        }
        pf_launcher_input(&s,PF_PAGE_NEXT);
    }
    s.platform=10;
    s.platform_index=11;
    draw(&s);
    CHECK(leftmost(300,608,row_y(4)+10,row_y(4)+24,MUTED)==604-5*12+2);
    s.platform=0;
    s.platform_index=1;
    s.opened=2;
    s.game_index=1;
    draw(&s);
    CHECK(rightmost(300,616,88,102,MUTED)==601);
    free(matches);
    pf_catalog_close(&c);
}

static void test_titles(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c;
    press(&s,"ADDDDA");
    CHECK(s.platform==4&&s.game_index==1);
    /* The tools row shifts the long title at record 20 to list index 21. */
    press(&s,"RRDDDDDD");
    CHECK(s.game_index==21);
    draw(&s);
    int y=row_y(21)+5;
    CHECK(rightmost(24,640,y,y+14,TEXT)<=603);
    CHECK(rightmost(24,640,y,y+14,TEXT)>590);
    for(int k=0;k<3;k++){
        int x=34+(44+k)*12;
        CHECK(px(x+2,y+10)==TEXT);
        CHECK(count_color(x,x+10,y,y+10,TEXT)==0);
    }
    for(uint32_t row=21;row<24;row++){
        CHECK(rightmost(24,640,row_y(row)+5,row_y(row)+19,TEXT)<=603);
    }
    /* The final GBA page contains punctuation and the CJK fallback boxes. */
    press(&s,"R");
    CHECK(s.game_index==23);
    draw(&s);
    y=row_y(22)+5;
    CHECK(count_color(34+3*12,34+4*12,y,y+14,TEXT)>0);
    CHECK(count_color(34+10*12,34+11*12,y,y+14,TEXT)>0);
    CHECK(count_color(34+12*12,34+13*12,y,y+14,TEXT)>0);
    y=row_y(23)+5;
    for(int k=0;k<3;k++){
        int x=34+k*12;
        CHECK(px(x,y)==TEXT);
        CHECK(px(x+9,y+13)==TEXT);
        CHECK(px(x+4,y+6)!=TEXT);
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
        CHECK(count_color(24,606,row_y((uint32_t)r)+38,row_y((uint32_t)r)+42,BG)==582*4);
    CHECK(count_color(500,616,418,425,MUTED)>0);   /* EMPTY CATALOG hint */
    CHECK(px(26,453)==BORDER);
    press(&s,"B");CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
    pf_catalog_close(&c);
}

/* Records that fail per-access checks are shown as unreadable, not skipped. */
static void test_unreadable_entry(void){
    pf_catalog c; pf_launcher s={0};
    open_catalog(&c,"browser.pfc");
    s.catalog=&c;
    press(&s,"AA");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.game_index==1);
    s.first[0]=c.count;
    draw(&s);
    CHECK(count_color(34,300,row_y(1)+5,row_y(1)+19,MUTED)>0);
    CHECK(count_color(34,616,row_y(1)+5,row_y(1)+19,TEXT)==0);
    s.first[0]=15;
    draw(&s);
    CHECK(count_color(34,616,row_y(1)+5,row_y(1)+19,TEXT)==0);
    pf_catalog_close(&c);
}

static const char search_keys[]=
    "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ0123" "456789.-'&";
static uint32_t search_query_cases, search_navigation_cases;

static int search_key_index(char key){
    if(key==' '){
        return 40;
    }
    if(key>='a'&&key<='z'){
        key=(char)(key-'a'+'A');
    }
    const char *found=strchr(search_keys,key);
    return found?(int)(found-search_keys):-1;
}

static void type_query(pf_launcher *state,const char *query){
    for(;*query;query++){
        int key=search_key_index(*query);
        if(key<0){
            CHECK(0);
            return;
        }
        state->search_index=(uint32_t)key;
        pf_launcher_input(state,PF_ACCEPT);
    }
}

static void open_search(pf_catalog *catalog,pf_launcher *state,uint32_t *matches,
                        unsigned platform){
    memset(state,0,sizeof *state);
    state->catalog=catalog;
    state->matches=matches;
    state->match_capacity=catalog->count;
    press(state,"A");
    for(unsigned i=0;i<platform;i++){
        pf_launcher_input(state,PF_DOWN);
    }
    pf_launcher_input(state,PF_ACCEPT);
    CHECK(pf_launcher_screen(state)==PF_SCREEN_GAMES&&state->game_index==1);
    pf_launcher_input(state,PF_UP);
    CHECK(state->game_index==0);
    pf_launcher_input(state,PF_ACCEPT);
    CHECK(pf_launcher_screen(state)==PF_SCREEN_SEARCH&&state->search_index==0);
}

static unsigned char reference_upper(unsigned char value){
    if(value>='a'&&value<='z'){
        return (unsigned char)(value-'a'+'A');
    }
    return value;
}

static int reference_match(pf_catalog *catalog,uint32_t record,unsigned platform,
                           const char *query,int hide_other_languages){
    pf_game game;
    char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(catalog,record,&game)||game.system!=platform){
        return 0;
    }
    if(hide_other_languages&&game.rank==PF_RANK_OTHER_LANGUAGE){
        return 0;
    }
    if(!*query){
        return 1;
    }
    if(!pf_catalog_string(catalog,game.title,title,sizeof title)){
        return 0;
    }
    size_t title_length=strlen(title),query_length=strlen(query);
    for(size_t start=0;start+query_length<=title_length;start++){
        size_t offset=0;
        for(;offset<query_length;offset++){
            unsigned char title_byte=(unsigned char)title[start+offset];
            unsigned char query_byte=(unsigned char)query[offset];
            if(title_byte<128&&query_byte<128){
                title_byte=reference_upper(title_byte);
                query_byte=reference_upper(query_byte);
            }
            if(title_byte!=query_byte){
                break;
            }
        }
        if(offset==query_length){
            return 1;
        }
    }
    return 0;
}

static void compare_matches(pf_catalog *catalog,pf_launcher *state,const char *query,
                            int hide_other_languages){
    uint32_t expected[512];
    uint32_t count=0;
    for(uint32_t record=0;record<catalog->count;record++){
        if(reference_match(catalog,record,state->platform,query,hide_other_languages)){
            CHECK(count<512);
            if(count<512){
                expected[count++]=record;
            }
        }
    }
    CHECK(state->match_count==count);
    for(uint32_t i=0;i<count&&i<state->match_count;i++){
        CHECK(state->matches[i]==expected[i]);
    }
}

static int query_is_supported(const char *query){
    for(size_t i=0;query[i];i++){
        if(search_key_index(query[i])<0){
            return 0;
        }
        if(i==0&&query[i]==' '){
            return 0;
        }
        if(i&&query[i]==' '&&query[i-1]==' '){
            return 0;
        }
    }
    return 1;
}

static void add_unique_query(char queries[][PF_LAUNCHER_QUERY_MAX+1u],
                             size_t *count,const char *query){
    for(size_t i=0;i<*count;i++){
        if(!strcmp(queries[i],query)){
            return;
        }
    }
    if(*count<512){
        strcpy(queries[(*count)++],query);
    }
}

static void test_existing_normalization_compatibility(void){
    pf_launcher state={0};
    state.opened=2;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);
    draw(&state);
    CHECK(pf_surface_hash(&surface)==0x75b6191fu);
    pf_launcher_input(&state,PF_UP);
    CHECK(state.opened==1);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);

    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    state=(pf_launcher){0};
    state.selected=1;
    state.opened=2;
    state.catalog=&catalog;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);
    draw(&state);
    CHECK(pf_surface_hash(&surface)==0xf988f4afu);

    state=(pf_launcher){0};
    state.opened=77;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_HOME);
    draw(&state);
    CHECK(pf_surface_hash(&surface)==0x3266a369u);

    /* opened=3 is the new Search level; 4 and above stay invalid as in be26ea1. */
    state=(pf_launcher){0};
    state.opened=4;
    state.catalog=&catalog;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_HOME);
    draw(&state);
    CHECK(pf_surface_hash(&surface)==0x3266a369u);

    /* be26ea1: a NULL catalog wins over stale counts and falls back to Mode. */
    state=(pf_launcher){0};
    state.opened=2;
    state.platform=3;
    state.counts[3]=5;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);
    pf_launcher_input(&state,PF_UP);
    CHECK(state.opened==1&&state.platform==3);

    state=(pf_launcher){0};
    state.selected=UINT32_MAX;
    state.opened=2;
    state.catalog=&catalog;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_HOME);

    state=(pf_launcher){0};
    state.catalog=&catalog;
    state.opened=2;
    state.platform=UINT32_MAX;
    state.game_index=100;
    pf_launcher_input(&state,PF_UP);
    CHECK(state.opened==1&&state.platform==12);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_PLATFORMS);

    state=(pf_launcher){0};
    state.catalog=&catalog;
    state.opened=1;
    state.platform=UINT32_MAX;
    pf_launcher_input(&state,PF_UP);
    CHECK(state.opened==1&&state.platform==12);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_PLATFORMS);

    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(matches){
        state=(pf_launcher){0};
        state.catalog=&catalog;
        state.matches=matches;
        state.match_capacity=catalog.count;
        state.opened=2;
        state.platform=1;
        state.counts[1]=1;
        state.game_index=1;
        state.match_count=1;
        pf_launcher_input(&state,PF_UP);
        CHECK(state.opened==1&&state.platform==0&&state.game_index==1);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_PLATFORMS);
        free(matches);
    }
    pf_catalog_close(&catalog);
}

static void test_navigation_backstack_differential(void){
    typedef struct {
        const char *actions;
        pf_screen base_screen;
        unsigned base_selected;
        unsigned base_platform;
        uint32_t base_game;
        uint32_t base_hash;
        pf_screen head_screen;
        unsigned head_selected;
        unsigned head_platform;
        uint32_t head_game;
        uint32_t head_hash;
        int same_logical_frame;
    } case_entry;
    /* Frozen be26ea1 launcher-snap results for the same key scripts. Head hash of the
     * Games case refreshed in Q09b: the Games footer now offers DETAILS. */
    static const case_entry cases[]={
        {"AAUABDBBA",PF_SCREEN_PLATFORMS,0,1,0,0x30fde6ed,
         PF_SCREEN_PLATFORMS,0,0,0,0x5a221578,0},
        {"AAUABBDB",PF_SCREEN_HOME,2,0,0,0xe7c810f7,
         PF_SCREEN_HOME,0,1,0,0x3266a369,0},
        {"AAUABDBBAA",PF_SCREEN_GAMES,0,1,0,0x44f22273,
         PF_SCREEN_GAMES,0,0,1,0x58c4e134,0},
        {"AAUABDBBD",PF_SCREEN_HOME,2,1,0,0xe7c810f7,
         PF_SCREEN_HOME,2,0,0,0xe7c810f7,1}
    };
    pf_catalog catalog;
    open_catalog(&catalog,"golden.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    for(size_t i=0;i<sizeof cases/sizeof cases[0];i++){
        pf_launcher state={0};
        state.catalog=&catalog;
        state.matches=matches;
        state.match_capacity=catalog.count;
        press(&state,cases[i].actions);
        CHECK(pf_launcher_screen(&state)==cases[i].head_screen);
        CHECK(state.selected==cases[i].head_selected);
        CHECK(state.platform==cases[i].head_platform);
        CHECK(state.game_index==cases[i].head_game);
        pf_launcher_draw(&surface,&state);
        uint32_t actual_hash=pf_surface_hash(&surface);
        int same_logical_state=pf_launcher_screen(&state)==cases[i].base_screen
            &&state.selected==cases[i].base_selected;
        if(cases[i].base_screen==PF_SCREEN_PLATFORMS
           ||cases[i].base_screen==PF_SCREEN_GAMES){
            same_logical_state=same_logical_state
                &&state.platform==cases[i].base_platform
                &&state.game_index==cases[i].base_game;
        }
        CHECK(actual_hash==cases[i].head_hash);
        CHECK(same_logical_state==cases[i].same_logical_frame);
        CHECK((actual_hash==cases[i].base_hash)==cases[i].same_logical_frame);
    }
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_search_matching(const char *catalog_name){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,catalog_name);
    uint32_t *matches=calloc(catalog.count?catalog.count:1,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);

    char queries[512][PF_LAUNCHER_QUERY_MAX+1u];
    size_t query_count=0;
    for(uint32_t record=0;record<catalog.count;record++){
        pf_game game;
        char title[PF_CATALOG_MAX_STRING+1];
        if(!pf_catalog_get(&catalog,record,&game)||game.system!=0
           ||!pf_catalog_string(&catalog,game.title,title,sizeof title)){
            continue;
        }
        size_t title_length=strlen(title);
        for(size_t start=0;start<title_length&&query_count<500;start++){
            for(size_t length=1;length<=3&&start+length<=title_length
                &&query_count<500;length++){
                char query[4];
                memcpy(query,title+start,length);
                query[length]='\0';
                if(query_is_supported(query)){
                    add_unique_query(queries,&query_count,query);
                }
            }
        }
    }
    static const char *const extra_queries[]={
        "a","AL","alp","TEST","SPACE","PUNCT","-","'","&","NO MATCH","CAF","ZZZ"
    };
    for(size_t i=0;i<sizeof extra_queries/sizeof extra_queries[0]&&query_count<448;i++){
        add_unique_query(queries,&query_count,extra_queries[i]);
    }
    uint32_t seed=0x08a5eedu;
    for(unsigned i=0;i<64&&query_count<512;i++){
        char query[4];
        seed=seed*1664525u+1013904223u;
        unsigned length=1+seed%3;
        for(unsigned j=0;j<length;j++){
            seed=seed*1664525u+1013904223u;
            query[j]=search_keys[seed%36];
        }
        query[length]='\0';
        add_unique_query(queries,&query_count,query);
    }

    search_query_cases+=(uint32_t)(query_count*2+1);
    for(size_t i=0;i<query_count;i++){
        for(int hide=0;hide<2;hide++){
            state.search_index=42;
            pf_launcher_input(&state,PF_ACCEPT);
            if(state.hide_other_languages!=hide){
                state.search_index=44;
                pf_launcher_input(&state,PF_ACCEPT);
            }
            type_query(&state,queries[i]);
            compare_matches(&catalog,&state,queries[i],hide);
        }
    }
    state.search_index=42;
    pf_launcher_input(&state,PF_ACCEPT);
    if(state.hide_other_languages){
        state.search_index=44;
        pf_launcher_input(&state,PF_ACCEPT);
    }
    compare_matches(&catalog,&state,"",0);
    if(!strcmp(catalog_name,"search-many.pfc")){
        CHECK(catalog.count==144&&state.match_count==144);
        state.search_index=44;
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(state.hide_other_languages&&state.match_count==108);
        compare_matches(&catalog,&state,"",1);
    }
    free(matches);
    pf_catalog_close(&catalog);
}

static void open_global_from_platform(pf_catalog *catalog,pf_launcher *state,
                                     uint32_t *matches,unsigned capacity){
    memset(state,0,sizeof *state);
    state->catalog=catalog;
    state->matches=matches;
    state->match_capacity=capacity;
    press(state,"A");
    pf_launcher_input(state,PF_UP);
    CHECK(state->platform_index==0);
    pf_launcher_input(state,PF_ACCEPT);
    CHECK(state->opened==5&&pf_launcher_screen(state)==PF_SCREEN_SEARCH);
}
static int reference_global_match(pf_catalog *catalog,uint32_t record,const char *query,
                                  int hide_other_languages){
    pf_game game;
    char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(catalog,record,&game)){
        return !*query;
    }
    if(hide_other_languages&&game.rank==PF_RANK_OTHER_LANGUAGE){
        return 0;
    }
    if(!*query){
        return 1;
    }
    if(!pf_catalog_string(catalog,game.title,title,sizeof title)){
        return 0;
    }
    size_t title_length=strlen(title),query_length=strlen(query);
    for(size_t start=0;start+query_length<=title_length;start++){
        size_t offset=0;
        for(;offset<query_length;offset++){
            unsigned char left=(unsigned char)title[start+offset];
            unsigned char right=(unsigned char)query[offset];
            if(left<128&&right<128){
                left=reference_upper(left);
                right=reference_upper(right);
            }
            if(left!=right){
                break;
            }
        }
        if(offset==query_length){
            return 1;
        }
    }
    return 0;
}
static void compare_global_matches(pf_catalog *catalog,pf_launcher *state,
                                   const char *query,int hide_other_languages){
    uint32_t expected[512],count=0;
    global_match_cases++;
    for(uint32_t record=0;record<catalog->count;record++){
        if(reference_global_match(catalog,record,query,hide_other_languages)){
            CHECK(count<512);
            if(count<512){
                expected[count++]=record;
            }
        }
    }
    CHECK(state->match_count==count);
    for(uint32_t i=0;i<count&&i<state->match_count;i++){
        CHECK(state->matches[i]==expected[i]);
    }
}
static void test_global_matching(const char *catalog_name){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,catalog_name);
    uint32_t *matches=calloc(catalog.count?catalog.count:1,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_global_from_platform(&catalog,&state,matches,catalog.count);
    compare_global_matches(&catalog,&state,"",0);
    static const char *const queries[]={"A","AL","NO MATCH"};
    for(size_t i=0;i<sizeof queries/sizeof queries[0];i++){
        state.search_index=42;
        pf_launcher_input(&state,PF_ACCEPT);
        state.hide_other_languages=0;
        type_query(&state,queries[i]);
        compare_global_matches(&catalog,&state,queries[i],0);
        state.search_index=44;
        pf_launcher_input(&state,PF_ACCEPT);
        compare_global_matches(&catalog,&state,queries[i],1);
        state.search_index=44;
        pf_launcher_input(&state,PF_ACCEPT);
        state.search_index=42;
        pf_launcher_input(&state,PF_ACCEPT);
    }
    type_query(&state,"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    CHECK(state.query_length==31);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==32&&state.query[32]=='\0');
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==32&&state.query[32]=='\0');
    free(matches);
    pf_catalog_close(&catalog);
}
static void test_global_navigation(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_global_from_platform(&catalog,&state,matches,catalog.count);
    type_query(&state,"A");
    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.hide_other_languages);
    uint32_t prior_count=state.match_count;
    CHECK(prior_count>7);
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==4&&state.global_index==0);
    CHECK(state.match_count==prior_count);
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.global_index==1);
    uint32_t target=state.matches[0];
    pf_game game;
    CHECK(pf_catalog_get(&catalog,target,&game));
    unsigned target_platform=game.system;
    /* A on a result opens its Details (user decision, 2026-12-07); B returns to it. */
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==6&&state.global_parent&&state.details_record==target);
    CHECK(state.platform==target_platform);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==6&&state.global_parent);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.global_index==1);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==5&&state.global_scope&&state.query[0]=='A');
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.global_index==1);
    CHECK(state.query_length==1&&state.query[0]=='A'&&state.hide_other_languages);
    state.global_index=8;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==6&&state.global_parent&&state.details_record==state.matches[7]);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.global_index==8);
    pf_launcher_input(&state,PF_SEARCH);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.global_index==8);
    state.global_index=1;
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.global_index==8);
    pf_launcher_input(&state,PF_LEFT);
    CHECK(state.global_index==1);
    pf_launcher_input(&state,PF_PAGE_NEXT);
    CHECK(state.global_index==8);
    pf_launcher_input(&state,PF_PAGE_PREV);
    CHECK(state.global_index==1);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==1&&state.platform_index==0);
    CHECK(state.query_length==0&&!state.hide_other_languages);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==5&&state.global_scope);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.global_index==0);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==1&&state.platform_index==0);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_global_result_boundaries(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_global_from_platform(&catalog,&state,matches,catalog.count);
    type_query(&state,"A");
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    uint32_t slots[]={1,7,8,state.match_count};
    for(size_t i=0;i<sizeof slots/sizeof slots[0];i++){
        uint32_t index=slots[i];
        if(!index||index>state.match_count){
            continue;
        }
        state.global_index=index;
        uint32_t record=state.matches[index-1];
        pf_game game;
        CHECK(pf_catalog_get(&catalog,record,&game));
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(state.opened==6&&state.platform==game.system);
        CHECK(state.details_record==record);
        pf_launcher_input(&state,PF_BACK);
        CHECK(state.opened==4&&state.global_index==index);
        CHECK(pf_list_page_start(state.global_index)==pf_list_page_start(index));
    }
    state.global_index=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==5);
    state.search_index=42;
    pf_launcher_input(&state,PF_ACCEPT);
    type_query(&state,"NO MATCH");
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==4&&state.match_count==0&&state.global_index==0);
    draw(&state);
    CHECK(count_color(440,616,418,425,MUTED)>0);
    free(matches);
    pf_catalog_close(&catalog);
}
static void test_global_buffer_and_shortcuts(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    pf_launcher state={0};
    uint32_t *small=calloc(1,sizeof *small);
    CHECK(small!=NULL);
    state.catalog=&catalog;
    press(&state,"A");
    pf_launcher_input(&state,PF_UP);
    state.matches=small;
    state.match_capacity=1;
    draw(&state);
    CHECK(px(26,453)==BORDER);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==1);
    state.matches=NULL;
    state.match_capacity=0;
    draw(&state);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==1);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==1&&!state.global_scope&&state.platform_index==0);
    pf_launcher_input(&state,PF_DOWN);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==2);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==2);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==1);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==0);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==0);
    free(small);
    state.selected=1;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_MODE);
    pf_catalog_close(&catalog);
}
static void test_global_capacity_platform_row(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(15,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=15;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_UP);
    draw(&state);
    CHECK(px(26,453)==BORDER);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==1&&state.platform==0);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==1&&state.platform_index==0&&!state.global_scope);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_result_games_normalization(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    press(&state,"A");
    state.opened=2;
    state.global_parent=1;
    state.global_scope=0;
    state.game_index=15;
    state.query[0]='Z';
    state.query[1]='\0';
    state.query_length=1;
    state.match_count=0;
    pf_launcher_input(&state,PF_DOWN);
    /* Only Details returns to Global Results; a Games list never does. */
    CHECK(state.opened==2&&!state.global_parent&&state.game_index==0);
    state.global_scope=1;
    state.game_index=15;
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.opened==2&&!state.global_scope&&state.game_index==0);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_global_query_survives_platform_search(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    press(&state,"A");
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_SEARCH);
    type_query(&state,"A");
    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.match_count==25&&state.global_query_length==1);
    pf_launcher_input(&state,PF_DOWN);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==6&&state.global_parent);
    /* Y in Details opens no search; B restores the saved global query and filter even when
     * the working query was overwritten meanwhile. */
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==6);
    state.query[0]='J';
    state.query_length=1;
    state.hide_other_languages=0;
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==4&&state.query_length==1&&state.query[0]=='A');
    CHECK(state.hide_other_languages&&state.match_count==25&&state.global_index==1);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_platform_page_prev_tool_row(void){
    pf_catalog catalog;
    open_catalog(&catalog,"golden.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    pf_launcher_input(&state,PF_ACCEPT);
    state.platform_index=7;
    state.platform=6;
    pf_launcher_input(&state,PF_PAGE_PREV);
    CHECK(state.platform_index==0&&state.platform==0);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==5&&state.global_scope);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_search_shortcut_noops_keep_query(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    open_search(&catalog,&state,matches,0);
    type_query(&state,"A");
    pf_launcher_input(&state,PF_SEARCH);
    pf_launcher_input(&state,PF_PAGE_NEXT);
    pf_launcher_input(&state,PF_PAGE_PREV);
    CHECK(state.opened==3&&state.query_length==1&&state.query[0]=='A');
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_global_search_shortcut_noops_keep_query(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    open_global_from_platform(&catalog,&state,matches,catalog.count);
    type_query(&state,"A");
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==5&&state.query_length==1&&state.query[0]=='A');
    pf_launcher_input(&state,PF_SEARCH);
    pf_launcher_input(&state,PF_PAGE_NEXT);
    pf_launcher_input(&state,PF_PAGE_PREV);
    CHECK(state.opened==5&&state.query_length==1&&state.query[0]=='A');
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_global_subtitle_and_indicator_minimum(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_SEARCH);
    type_query(&state,"A");
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    state.global_index=1;
    while(state.global_index<=state.match_count){
        pf_game game;
        if(pf_catalog_get(&catalog,matches[state.global_index-1],&game)
           &&game.system==4){
            break;
        }
        state.global_index++;
    }
    CHECK(state.global_index<=state.match_count);
    draw(&state);
    uint32_t expected_pixels[W*H]={0};
    pf_surface expected={expected_pixels,W,H,W};
    pf_text_draw(&expected,34,row_y(state.global_index%PF_LAUNCHER_PAGE_ROWS)+23,
                 "GAME BOY ADVANCE",1,MUTED);
    int subtitle_y=row_y(state.global_index%PF_LAUNCHER_PAGE_ROWS)+23;
    for(int y=subtitle_y;y<subtitle_y+8;y++){
        for(int x=34;x<220;x++){
            if(expected_pixels[y*W+x]!=0){
                CHECK(px(x,y)==expected_pixels[y*W+x]);
            }
        }
    }
    pf_clear(&surface,BG);
    pf_list_page_indicator(&surface,0,441u*PF_LIST_PAGE_ROWS);
    CHECK(count_color(609,610,120,420,GREEN)>=12);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_page_indicator(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"search-many.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_global_from_platform(&catalog,&state,matches,catalog.count);
    state.opened=4;
    state.global_index=0;
    draw(&state);
    CHECK(px(609,126)==GREEN);
    state.global_index=PF_LAUNCHER_PAGE_ROWS*10u;
    draw(&state);
    CHECK(px(609,264)==GREEN);
    state.global_index=state.match_count;
    draw(&state);
    CHECK(px(609,403)==GREEN);
    state.match_count=PF_LAUNCHER_PAGE_ROWS-1;
    state.global_index=0;
    draw(&state);
    CHECK(px(609,126)!=GREEN);
    free(matches);
    pf_catalog_close(&catalog);
}
static unsigned expected_down_focus(uint32_t focus){
    static const uint32_t action_for_column[]={40,40,40,41,41,42,42,43,43,43};
    if(focus>=40){
        return 44;
    }
    unsigned row=focus/10;
    unsigned column=focus%10;
    return row<3?(row+1)*10+column:action_for_column[column];
}

static uint32_t expected_action_column(unsigned column){
    static const uint32_t action_for_column[]={40,40,40,41,41,42,42,43,43,43};
    return action_for_column[column];
}

static void test_search_navigation(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);
    for(uint32_t focus=0;focus<=44;focus++){
        for(unsigned remembered=0;remembered<10;remembered++){
            for(unsigned action=0;action<4;action++){
                uint32_t expected=focus;
                unsigned row=focus<40?focus/10:focus<44?4:5;
                unsigned column=focus<40?focus%10:0;
                state.search_index=focus;
                state.remembered_col=remembered;
                if(focus<40){
                    if(action==PF_UP&&row>0){
                        expected=focus-10;
                    }else if(action==PF_DOWN){
                        expected=expected_down_focus(focus);
                    }else if(action==PF_LEFT&&column>0){
                        expected=focus-1;
                    }else if(action==PF_RIGHT&&column<9){
                        expected=focus+1;
                    }
                }else if(focus<44){
                    if(action==PF_LEFT&&focus>40){
                        expected=focus-1;
                    }else if(action==PF_RIGHT&&focus<43){
                        expected=focus+1;
                    }else if(action==PF_DOWN){
                        expected=44;
                    }else if(action==PF_UP){
                        expected=30+remembered;
                    }
                }else if(action==PF_UP){
                    expected=expected_action_column(remembered);
                }
                search_navigation_cases++;
                pf_launcher_input(&state,(pf_action)action);
                CHECK(state.search_index==expected);
            }
        }
    }
    for(uint32_t focus=0;focus<=44;focus++){
        pf_launcher copy=state;
        copy.search_index=focus;
        copy.query_length=0;
        copy.query[0]='\0';
        copy.hide_other_languages=0;
        search_navigation_cases++;
        pf_launcher_input(&copy,PF_ACCEPT);
        if(focus==43){
            CHECK(copy.opened==2&&copy.game_index==1);
            search_navigation_cases++;
            pf_launcher_input(&copy,PF_BACK);
            CHECK(copy.opened==1);
        }else{
            CHECK(copy.opened==3);
            if(focus<40){
                CHECK(copy.query_length==1&&copy.query[0]==search_keys[focus]);
            }else if(focus==44){
                CHECK(copy.hide_other_languages==1);
            }else{
                CHECK(copy.query_length==0);
            }
            search_navigation_cases++;
            pf_launcher_input(&copy,PF_BACK);
            CHECK(copy.opened==2&&copy.game_index==(copy.match_count?1:0));
        }
    }
    state.search_index=UINT32_MAX;
    pf_launcher_input(&state,PF_LEFT);
    CHECK(state.search_index==44);
    state.search_index=0;
    pf_launcher_input(&state,PF_SEARCH);
    CHECK(state.opened==3&&state.search_index==0);
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.opened==2);
    free(matches);
    pf_catalog_close(&catalog);
}

#define SEARCH_SPACE_INDEX 40u

static void test_search_edit_and_scope(void){
    CHECK(PF_LAUNCHER_QUERY_MAX==32u);
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);
    state.search_index=0;
    /* N-1 accepts one key; key N+1 is rejected after reaching the shared cap. */
    memset(state.query,'A',PF_LAUNCHER_QUERY_MAX-1);
    state.query_length=PF_LAUNCHER_QUERY_MAX-1;
    state.query[PF_LAUNCHER_QUERY_MAX-1]='\0';
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==PF_LAUNCHER_QUERY_MAX
          &&state.query[PF_LAUNCHER_QUERY_MAX]=='\0');
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==PF_LAUNCHER_QUERY_MAX
          &&state.query[PF_LAUNCHER_QUERY_MAX]=='\0');

    state.search_index=SEARCH_SPACE_INDEX;
    /* The space action shares the max-length predicate with its footer. */
    draw(&state);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==PF_LAUNCHER_QUERY_MAX);

    state.search_index=SEARCH_SPACE_INDEX;
    state.query_length=PF_LAUNCHER_QUERY_MAX-1;
    state.query[PF_LAUNCHER_QUERY_MAX-1]='A';
    state.query[PF_LAUNCHER_QUERY_MAX]='\0';
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==PF_LAUNCHER_QUERY_MAX
          &&state.query[PF_LAUNCHER_QUERY_MAX-1]==' ');
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==PF_LAUNCHER_QUERY_MAX);
    state.query_length=0;
    state.query[0]='\0';
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==0);
    state.query[0]='A';
    state.query[1]=' ';
    state.query[2]='\0';
    state.query_length=2;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==2);
    state.search_index=41;
    state.query_length=0;
    state.query[0]='\0';
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==0);
    type_query(&state,"ABC");
    state.search_index=41;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(!strcmp(state.query,"AB"));
    state.search_index=42;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==0&&state.query[0]=='\0');

    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.hide_other_languages==1);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.hide_other_languages==0);
    type_query(&state,"ALP");
    pf_launcher done=state,back=state;
    done.search_index=43;
    pf_launcher_input(&done,PF_ACCEPT);
    pf_launcher_input(&back,PF_BACK);
    CHECK(done.opened==2&&back.opened==2);
    CHECK(done.game_index==back.game_index);
    CHECK(done.query_length==back.query_length);
    CHECK(!strcmp(done.query,back.query));
    CHECK(done.hide_other_languages==back.hide_other_languages);

    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    CHECK(!strcmp(state.query,"ALP"));
    CHECK(state.game_index==(state.match_count?1:0));
    pf_launcher_input(&state,PF_UP);
    CHECK(state.game_index==0);
    pf_launcher_input(&state,PF_ACCEPT);
    state.search_index=42;
    pf_launcher_input(&state,PF_ACCEPT);
    type_query(&state,"B");
    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    CHECK(!strcmp(state.query,"B")&&state.hide_other_languages);
    state.search_index=43;
    state.remembered_col=8;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_PLATFORMS);
    CHECK(state.query_length==0&&!state.hide_other_languages);
    CHECK(state.search_index==0&&state.remembered_col==0);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.platform==7);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.platform==7&&state.query_length==0&&!state.hide_other_languages);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_no_match_return_focus(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);
    type_query(&state,"ZZZ");
    CHECK(state.match_count==0);
    pf_launcher done=state,back=state;
    done.search_index=43;
    pf_launcher_input(&done,PF_ACCEPT);
    pf_launcher_input(&back,PF_BACK);
    CHECK(done.opened==2&&back.opened==2);
    CHECK(done.game_index==0&&back.game_index==0);
    CHECK(done.match_count==0&&back.match_count==0);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_filtered_paging(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"search-many.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);
    type_query(&state,"ALPHA");
    CHECK(state.match_count==40);
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    CHECK(state.game_index==1&&state.match_count==40);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.game_index==8);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.game_index==15);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.game_index==22);
    pf_launcher_input(&state,PF_LEFT);
    CHECK(state.game_index==15);
    pf_launcher_input(&state,PF_UP);
    CHECK(state.game_index==14);
    state.game_index=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_SEARCH);
    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.hide_other_languages&&state.match_count==30);
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(state.game_index==8);
    for(unsigned i=0;i<8;i++){
        pf_launcher_input(&state,PF_UP);
    }
    CHECK(state.game_index==0);
    pf_launcher shortcut=state;
    shortcut.game_index=1;
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==8);
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==15);
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==22);
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==29);
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==29);
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==22);
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==15);
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==8);
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==1);
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==1);
    shortcut.game_index=7;
    pf_launcher_input(&shortcut,PF_PAGE_PREV);
    CHECK(shortcut.game_index==0);
    pf_launcher_input(&shortcut,PF_PAGE_NEXT);
    CHECK(shortcut.game_index==7);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_search_buffer_and_empty(void){
    pf_catalog catalog;
    pf_launcher state={0};
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    open_search(&catalog,&state,matches,0);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    state.matches=NULL;
    state.match_capacity=0;
    state.game_index=0;
    draw(&state);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    CHECK(px(26,453)==BORDER);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);

    uint32_t *small=calloc(1,sizeof *small);
    CHECK(small!=NULL);
    state.matches=small;
    state.match_capacity=1;
    draw(&state);
    CHECK(count_color(400,616,450,457,MUTED)>0);
    CHECK(px(26,453)==BORDER);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    free(small);
    free(matches);
    pf_catalog_close(&catalog);
}

static uint32_t fuzz_rng=0x5a17c9e3u;

static uint32_t fuzz_next(void){
    fuzz_rng^=fuzz_rng<<13;
    fuzz_rng^=fuzz_rng>>17;
    fuzz_rng^=fuzz_rng<<5;
    return fuzz_rng;
}

static pf_launcher state_for_screen(pf_catalog *catalog,uint32_t *matches,
                                    pf_screen screen){
    pf_launcher state={0};
    state.catalog=catalog;
    state.matches=matches;
    state.match_capacity=catalog->count;
    if(screen==PF_SCREEN_HOME||screen==PF_SCREEN_MODE){
        pf_launcher_input(&state,PF_ACCEPT);
        state.opened=0;
        if(screen==PF_SCREEN_MODE){
            state.selected=1;
            pf_launcher_input(&state,PF_ACCEPT);
        }
    }else if(screen==PF_SCREEN_PLATFORMS){
        pf_launcher_input(&state,PF_ACCEPT);
    }else if(screen==PF_SCREEN_GAMES||screen==PF_SCREEN_SEARCH){
        pf_launcher_input(&state,PF_ACCEPT);
        pf_launcher_input(&state,PF_ACCEPT);
        if(screen==PF_SCREEN_SEARCH){
            pf_launcher_input(&state,PF_UP);
            pf_launcher_input(&state,PF_ACCEPT);
        }
    }else if(screen==PF_SCREEN_GLOBAL_RESULTS){
        pf_launcher_input(&state,PF_ACCEPT);
        pf_launcher_input(&state,PF_UP);
        pf_launcher_input(&state,PF_ACCEPT);
        state.search_index=43;
        pf_launcher_input(&state,PF_ACCEPT);
    }else if(screen==PF_SCREEN_DETAILS){
        pf_launcher_input(&state,PF_ACCEPT);
        pf_launcher_input(&state,PF_ACCEPT);
        pf_launcher_input(&state,PF_ACCEPT);
    }
    return state;
}

static unsigned draw_fuzz_state(pf_surface *surface,const pf_launcher *state){
    pf_screen screen=pf_launcher_screen(state);
    unsigned index=(unsigned)screen;
    if(index<7)pf_launcher_draw(surface,state);
    return index<7?index:0;
}

static void check_normalized_fields(const pf_launcher *state){
    CHECK(state->query_length<=PF_LAUNCHER_QUERY_MAX);
    CHECK(state->query[state->query_length]=='\0');
    for(uint32_t i=0;i<state->query_length;i++){
        unsigned char byte=(unsigned char)state->query[i];
        CHECK(byte>=32&&byte<=126);
    }
    CHECK(state->search_index<=44&&state->remembered_col<=9);
    CHECK(state->hide_other_languages==0||state->hide_other_languages==1);
    CHECK(state->global_scope==0||state->global_scope==1);
    CHECK(state->global_parent==0||state->global_parent==1);
    CHECK(state->global_query_length<=PF_LAUNCHER_QUERY_MAX);
    if(state->global_query_length<=PF_LAUNCHER_QUERY_MAX){
        CHECK(state->global_query[state->global_query_length]=='\0');
        for(uint32_t i=0;i<state->global_query_length;i++){
            unsigned char byte=(unsigned char)state->global_query[i];
            CHECK(byte>=32&&byte<=126);
        }
    }
    CHECK(state->global_hide_other_languages==0||state->global_hide_other_languages==1);
    CHECK(state->platform_index<=PF_CATALOG_SYSTEM_COUNT);
    CHECK(state->global_index<=state->catalog->count);
    CHECK(state->match_count<=state->match_capacity);
}

static void test_normalize_fuzz(void){
    static const char *const screen_names[]={
        "home","mode","platforms","games","search","global-results","details"
    };
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    uint32_t pixel=0;
    pf_surface tiny={&pixel,1,1,1};
    for(unsigned invalid=0;invalid<2;invalid++){
        for(unsigned target=0;target<7;target++){
            pf_launcher seed=state_for_screen(&catalog,matches,(pf_screen)target);
            if(invalid){
                if(target==PF_SCREEN_HOME)seed.opened=-1;
                else if(target==PF_SCREEN_MODE)seed.opened=2;
                else if(target==PF_SCREEN_PLATFORMS)seed.platform=UINT32_MAX;
                else if(target==PF_SCREEN_GAMES)seed.game_index=UINT32_MAX;
                else{
                    seed.global_index=UINT32_MAX;
                    seed.platform_index=UINT32_MAX;
                    seed.query_length=UINT32_MAX;
                    seed.match_count=UINT32_MAX;
                    seed.search_index=UINT32_MAX;
                    seed.remembered_col=UINT32_MAX;
                    seed.hide_other_languages=-9;
                    seed.matches=NULL;
                    seed.match_capacity=0;
                    memset(seed.query,0xff,sizeof seed.query);
                }
            }
            for(unsigned action=0;action<=PF_ACTION_COUNT;action++){
                pf_launcher state=seed;
                unsigned before=draw_fuzz_state(&tiny,&state);
                normalize_draws[invalid][before]++;
                pf_action key=action==PF_ACTION_COUNT?(pf_action)99:(pf_action)action;
                if(!invalid&&action<PF_ACTION_COUNT){
                    sequence_events[target][action]++;
                }
                pf_launcher_input(&state,key);
                check_normalized_fields(&state);
                unsigned after=draw_fuzz_state(&tiny,&state);
                normalize_draws[invalid][after]++;
            }
        }
    }

    for(unsigned iteration=0;iteration<2000;iteration++){
        unsigned target=iteration%6;
        pf_launcher seed=state_for_screen(&catalog,matches,(pf_screen)target);
        seed.platform=fuzz_next()%(PF_CATALOG_SYSTEM_COUNT+2);
        seed.game_index=fuzz_next();
        seed.query_length=fuzz_next();
        seed.match_count=fuzz_next();
        seed.search_index=fuzz_next();
        seed.remembered_col=fuzz_next();
        seed.hide_other_languages=(int)fuzz_next();
        seed.match_capacity=fuzz_next()%(catalog.count+1);
        if(fuzz_next()&1)seed.matches=NULL;
        for(unsigned i=0;i<sizeof seed.query;i++){
            seed.query[i]=(char)fuzz_next();
        }
        for(unsigned action=0;action<=PF_ACTION_COUNT;action++){
            pf_launcher state=seed;
            unsigned before=draw_fuzz_state(&tiny,&state);
            normalize_draws[2][before]++;
            pf_action key=action==PF_ACTION_COUNT?(pf_action)99:(pf_action)action;
            pf_launcher_input(&state,key);
            check_normalized_fields(&state);
            unsigned after=draw_fuzz_state(&tiny,&state);
            normalize_draws[2][after]++;
        }
    }
    for(unsigned trial=0;trial<600;trial++){
        unsigned target=trial%6;
        pf_launcher state=state_for_screen(&catalog,matches,(pf_screen)target);
        for(unsigned step=0;step<20;step++){
            pf_action action=(pf_action)(fuzz_next()%PF_ACTION_COUNT);
            pf_launcher_input(&state,action);
            check_normalized_fields(&state);
            draw_fuzz_state(&tiny,&state);
            sequence_steps++;
        }
    }
    for(unsigned screen=0;screen<7;screen++){
        for(unsigned action=0;action<PF_ACTION_COUNT;action++){
            CHECK(sequence_events[screen][action]>0);
        }
    }
    for(unsigned screen=0;screen<7;screen++){
        CHECK(normalize_draws[0][screen]>0);
        CHECK(normalize_draws[1][screen]>0);
        CHECK(normalize_draws[2][screen]>0);
    }
    printf("launcher-normalize-coverage:");
    for(unsigned screen=0;screen<7;screen++){
        printf(" %s valid=%u invalid=%u random=%u",screen_names[screen],
               normalize_draws[0][screen],normalize_draws[1][screen],
               normalize_draws[2][screen]);
    }
    printf(" random_iterations=2000 state_event_pairs=63/63 sequence_steps=%u\n",
           sequence_steps);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_unreadable_search_semantics(void){
    char source[1024],destination[1024];
    snprintf(source,sizeof source,"%s/catalog/search-many.pfc",fixtures);
    snprintf(destination,sizeof destination,"build/launcher-unreadable.pfc");
    FILE *input=fopen(source,"rb");
    FILE *output=fopen(destination,"wb");
    CHECK(input&&output);
    if(!input||!output){
        if(input){
            fclose(input);
        }
        if(output){
            fclose(output);
        }
        return;
    }
    int byte;
    while((byte=fgetc(input))!=EOF){
        if(fputc(byte,output)==EOF){
            CHECK(0);
            break;
        }
    }
    fclose(input);
    CHECK(fclose(output)==0);

    pf_catalog catalog={0};
    CHECK(pf_catalog_open(&catalog,destination));
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    open_search(&catalog,&state,matches,0);

    FILE *rw=fopen(destination,"r+b");
    CHECK(rw!=NULL);
    if(rw){
        const unsigned char invalid_rank[4]={4,0,0,0};
        CHECK(fseek(rw,20,SEEK_SET)==0);
        CHECK(fwrite(invalid_rank,1,4,rw)==4);
        CHECK(fflush(rw)==0);
        fclose(rw);
    }
    fclose(catalog.file);
    catalog.file=fopen(destination,"rb");
    CHECK(catalog.file!=NULL);
    state.search_index=44;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.hide_other_languages&&state.match_count==108&&state.matches[0]==0);
    type_query(&state,"ZZZ");
    CHECK(state.match_count==0);
    state.search_index=42;
    pf_launcher_input(&state,PF_ACCEPT);

    rw=fopen(destination,"r+b");
    CHECK(rw!=NULL);
    if(rw){
        const unsigned char valid_rank[4]={0,0,0,0};
        CHECK(fseek(rw,20,SEEK_SET)==0);
        CHECK(fwrite(valid_rank,1,4,rw)==4);
        CHECK(fflush(rw)==0);
        fclose(rw);
    }
    fclose(catalog.file);
    catalog.file=fopen(destination,"rb");
    CHECK(catalog.file!=NULL);
    uint32_t unreadable_record=UINT32_MAX;
    char title[PF_CATALOG_MAX_STRING+1];
    for(uint32_t i=0;i<catalog.count;i++){
        pf_game game;
        if(pf_catalog_get(&catalog,i,&game)&&game.system==0
           &&game.rank==PF_RANK_OTHER_LANGUAGE
           &&pf_catalog_string(&catalog,game.title,title,sizeof title)
           &&strlen(title)==PF_CATALOG_MAX_STRING){
            unreadable_record=i;
            break;
        }
    }
    CHECK(unreadable_record!=UINT32_MAX);
    if(unreadable_record!=UINT32_MAX){
        pf_game game;
        CHECK(pf_catalog_get(&catalog,unreadable_record,&game));
        rw=fopen(destination,"r+b");
        CHECK(rw!=NULL);
        if(rw){
            long terminator=(long)catalog.pool+(long)game.title
                +(long)PF_CATALOG_MAX_STRING;
            CHECK(fseek(rw,terminator,SEEK_SET)==0);
            CHECK(fputc('Q',rw)=='Q');
            CHECK(fflush(rw)==0);
            fclose(rw);
        }
        fclose(catalog.file);
        catalog.file=fopen(destination,"rb");
        CHECK(catalog.file!=NULL);
        state.search_index=42;
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(state.match_count==109);
        int found=0;
        for(uint32_t i=0;i<state.match_count;i++){
            if(state.matches[i]==unreadable_record){
                found=1;
            }
        }
        CHECK(found);
    }
    free(matches);
    pf_catalog_close(&catalog);
}


static void test_details_navigation_and_favorite(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    state.gaming=gaming;
    press(&state,"AA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.game_index==1);
    CHECK(state.details_focus==0);
    pf_game selected_game;
    char game_path[PF_CATALOG_MAX_STRING+1u];
    char game_id[PF_GS_MAX_GAME_ID+1u];
    CHECK(pf_catalog_get(&catalog,0,&selected_game));
    CHECK(pf_catalog_string(&catalog,selected_game.path,game_path,sizeof game_path));
    CHECK(pf_storage_game_id("main",selected_game.system,game_path,
                             strlen(game_path),game_id,sizeof game_id)==PF_STORAGE_OK);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_gs_is_favorite(gaming,game_id));
    CHECK(state.gaming_dirty==1);
    CHECK(state.details_focus==0);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(!pf_gs_is_favorite(gaming,game_id));
    CHECK(state.gaming_dirty==1);
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.details_focus==1);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==1&&state.gaming_dirty==1);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_PLATFORMS);

    state=(pf_launcher){0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_ACCEPT);
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_DOWN);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.global_parent&&pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_index==1);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void open_first_game(pf_catalog *catalog,pf_launcher *state,
                            uint32_t *matches,pf_gaming_state *gaming){
    *state=(pf_launcher){0};
    state->catalog=catalog;
    state->matches=matches;
    state->match_capacity=catalog->count;
    state->gaming=gaming;
    pf_launcher_input(state,PF_ACCEPT);
    pf_launcher_input(state,PF_ACCEPT);
    CHECK(pf_launcher_screen(state)==PF_SCREEN_GAMES);
}
static void write_u32le(FILE *file,uint32_t value){
    unsigned char bytes[4]={
        (unsigned char)value,(unsigned char)(value>>8),
        (unsigned char)(value>>16),(unsigned char)(value>>24)
    };
    CHECK(fwrite(bytes,1,sizeof bytes,file)==sizeof bytes);
}
static void test_details_game_id_limit(void){
    char catalog_path[256];
    snprintf(catalog_path,sizeof catalog_path,"build/launcher-long-path.pfc");
    char relative[PF_CATALOG_MAX_STRING+1u];
    memcpy(relative,"WS/",3);
    memset(relative+3,'a',PF_CATALOG_MAX_STRING-3u);
    relative[PF_CATALOG_MAX_STRING]='\0';
    FILE *file=fopen(catalog_path,"wb");
    CHECK(file!=NULL);
    if(!file){
        return;
    }
    CHECK(fwrite("PFC1",1,4,file)==4);
    write_u32le(file,1);
    write_u32le(file,32);
    write_u32le(file,9u+PF_CATALOG_MAX_STRING+1u);
    write_u32le(file,13);
    write_u32le(file,0);
    write_u32le(file,0);
    write_u32le(file,9);
    CHECK(fwrite("Boundary\0",1,9,file)==9);
    CHECK(fwrite(relative,1,PF_CATALOG_MAX_STRING,file)==PF_CATALOG_MAX_STRING);
    CHECK(fputc(0,file)==0);
    CHECK(fclose(file)==0);
    pf_catalog catalog={0};
    CHECK(pf_catalog_open(&catalog,catalog_path));
    if(!catalog.file){
        return;
    }
    uint32_t *matches=calloc(1,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    state.gaming=gaming;
    pf_launcher_input(&state,PF_ACCEPT);
    for(unsigned i=0;i<13;i++){
        pf_launcher_input(&state,PF_DOWN);
    }
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    state.rom_root_id="abcdefghijklmnopqrstuvwxyz123456";
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0);
    pf_game game;
    char path[PF_CATALOG_MAX_STRING+1u];
    char id[PF_GS_MAX_GAME_ID+1u];
    CHECK(pf_catalog_get(&catalog,0,&game));
    CHECK(pf_catalog_string(&catalog,game.path,path,sizeof path));
    CHECK(pf_storage_game_id(state.rom_root_id,game.system,path,strlen(path),id,
                             sizeof id)==PF_STORAGE_OK);
    CHECK(strlen(id)==PF_GS_MAX_GAME_ID);
    draw(&state);
    int value_right=rightmost(250,616,151,166,TEXT);
    CHECK(value_right==597);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_gs_is_favorite(gaming,id)&&state.gaming_dirty==1);
    pf_launcher_input(&state,PF_BACK);
    state.gaming_dirty=0;
    state.rom_root_id="abcdefghijklmnopqrstuvwxyz1234567";
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==1);
    state.details_focus=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==1&&state.gaming_dirty==0);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_title_fits(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state={0};
    state.catalog=&catalog;
    state.matches=matches;
    state.match_capacity=catalog.count;
    press(&state,"ADDDDARRDDDDDDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.game_index==21);
    draw(&state);
    int title_right=rightmost(24,640,PF_LIST_TITLE_Y,PF_LIST_TITLE_Y+24,GREEN);
    CHECK(title_right>400&&title_right<=600);
    free(matches);
    pf_catalog_close(&catalog);
}

static void test_details_edges_and_inert_play(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_SEARCH);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_DOWN);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0);
    pf_launcher_input(&state,PF_UP);
    CHECK(state.details_focus==0);
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.details_focus==1);
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.details_focus==1);
    pf_launcher before=state;
    size_t favorite_count=gaming->favorite_count;
    size_t history_count=gaming->history_count;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==before.details_focus);
    CHECK(state.opened==before.opened&&state.game_index==before.game_index);
    CHECK(state.gaming_dirty==before.gaming_dirty);
    CHECK(state.gaming_save_status==before.gaming_save_status);
    CHECK(state.gaming_action_status==before.gaming_action_status);
    CHECK(gaming->favorite_count==favorite_count&&gaming->history_count==history_count);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==2);

    open_first_game(&catalog,&state,matches,NULL);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==1);
    draw(&state);
    CHECK(px(26,453)==BORDER);
    CHECK(count_color(390,616,350,360,MUTED)>0);
    CHECK(count_color(390,616,450,457,MUTED)>0);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_dirty==0);
    CHECK(state.details_focus==1);
    state.details_focus=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_dirty==0);

    open_first_game(&catalog,&state,matches,gaming);
    state.rom_root_id="abcdefghijklmnopqrstuvwxyz1234567";
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==1);
    state.details_focus=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_dirty==0);
    draw(&state);
    CHECK(count_color(390,616,450,457,MUTED)>0);

    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    gaming->next_seq=0;
    state.details_focus=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_action_status==PF_GS_INVALID);
    CHECK(state.gaming_dirty==0&&gaming->next_seq==0);
    draw(&state);
    CHECK(count_color(390,616,450,457,MUTED)>0);
    gaming->next_seq=1;

    for(size_t i=0;i<PF_GS_MAX_FAVORITES;i++){
        snprintf(gaming->favorites[i].game_id,
                 sizeof gaming->favorites[i].game_id,
                 "game:v1:main:0:FC/g-%04lu.nes",(unsigned long)i);
    }
    gaming->favorite_count=PF_GS_MAX_FAVORITES;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==1);
    state.details_focus=0;
    state.gaming_dirty=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==PF_GS_MAX_FAVORITES);
    CHECK(state.gaming_dirty==0&&state.gaming_action_status==PF_GS_OK);
    draw(&state);
    CHECK(count_color(390,616,450,457,MUTED)>0);
    state.gaming_save_status=PF_GS_READ_ONLY;
    draw(&state);
    CHECK(count_color(34,610,306,316,MUTED)>0);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_action_status_resets_on_entry(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher fresh;
    open_first_game(&catalog,&fresh,matches,gaming);
    pf_launcher_input(&fresh,PF_ACCEPT);
    CHECK(pf_launcher_screen(&fresh)==PF_SCREEN_DETAILS&&fresh.details_focus==0);
    draw(&fresh);
    uint32_t fresh_hash=pf_surface_hash(&surface);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    gaming->next_seq=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_action_status==PF_GS_INVALID);
    gaming->next_seq=1;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0);
    CHECK(state.gaming_action_status==PF_GS_OK);
    draw(&state);
    CHECK(pf_surface_hash(&surface)==fresh_hash);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_invalid_index_normalizes_to_games(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher games;
    open_first_game(&catalog,&games,matches,NULL);
    uint32_t count=games.match_count;
    CHECK(count>1u);
    games.game_index=count;
    draw(&games);
    uint32_t want=pf_surface_hash(&surface);
    pf_launcher stale=games;
    stale.opened=6;
    stale.game_index=count+1u;
    CHECK(pf_launcher_screen(&stale)==PF_SCREEN_GAMES);
    draw(&stale);
    CHECK(pf_surface_hash(&surface)==want);
    stale.game_index=0;
    CHECK(pf_launcher_screen(&stale)==PF_SCREEN_GAMES);
    /* Filtered list: an index past match_count but within the platform total. */
    pf_launcher filtered=games;
    filtered.match_count=1u;
    filtered.game_index=1u;
    draw(&filtered);
    uint32_t want_filtered=pf_surface_hash(&surface);
    stale=filtered;
    stale.opened=6;
    stale.game_index=2u;
    CHECK(stale.game_index<=stale.counts[stale.platform]);
    CHECK(pf_launcher_screen(&stale)==PF_SCREEN_GAMES);
    draw(&stale);
    CHECK(pf_surface_hash(&surface)==want_filtered);
    free(matches);
    pf_catalog_close(&catalog);
}

/* Exact text checks: compare against the reference widget/text rendering. */
static uint32_t ref_pixels[W*H];
static pf_surface ref_surface={ref_pixels,W,H,W};
static int footer_is(const char *label,int enabled,const char *reason){
    for(int i=0;i<W*H;i++)ref_pixels[i]=PF_COLOR_BG;
    pf_footer(&ref_surface,label,enabled,PF_COLOR_GAMING,reason);
    for(int y=PF_FOOTER_RULE_Y;y<H;y++){
        for(int x=0;x<W;x++){
            if(ref_pixels[y*W+x]!=pixels[y*W+x])return 0;
        }
    }
    return 1;
}
#define DETAILS_REASON_Y 350
static int favorite_reason_is(const char *reason){
    for(int i=0;i<W*H;i++)ref_pixels[i]=0;
    if(reason)pf_text_draw_right(&ref_surface,604,DETAILS_REASON_Y,reason,1,PF_COLOR_MUTED);
    for(int y=DETAILS_REASON_Y;y<DETAILS_REASON_Y+PF_GLYPH_H;y++){
        for(int x=300;x<=604;x++){
            if((ref_pixels[y*W+x]==PF_COLOR_MUTED)!=(pixels[y*W+x]==PF_COLOR_MUTED))return 0;
        }
    }
    return 1;
}
static int catalog_game_id(pf_catalog *catalog,uint32_t record,char *id,size_t size){
    pf_game game;
    char path[PF_CATALOG_MAX_STRING+1u];
    return pf_catalog_get(catalog,record,&game)
        &&pf_catalog_string(catalog,game.path,path,sizeof path)
        &&pf_storage_game_id("main",game.system,path,strlen(path),id,size)==PF_STORAGE_OK;
}
static void fill_favorites(pf_gaming_state *gaming,unsigned count){
    char id[64];
    for(unsigned i=0;i<count;i++){
        snprintf(id,sizeof id,"game:v1:main:0:fill/%04u.zip",i);
        CHECK(pf_gs_set_favorite(gaming,id,1)==PF_GS_OK);
    }
}

static void test_details_reason_text(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state;
    char id[PF_GS_MAX_GAME_ID+1u];

    open_first_game(&catalog,&state,matches,NULL);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==1);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES NOT CONFIGURED"));
    CHECK(footer_is("PLAY",0,"NO EMULATOR MAP"));

    pf_gs_init(gaming);
    open_first_game(&catalog,&state,matches,gaming);
    CHECK(catalog_game_id(&catalog,state.matches[0],id,sizeof id));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==0);
    draw(&state);
    CHECK(favorite_reason_is(NULL));
    CHECK(footer_is("ADD",1,NULL));
    gaming->next_seq=0;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_action_status==PF_GS_INVALID);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    CHECK(footer_is("ADD",0,"FAVORITES UNAVAILABLE"));
    /* The row is drawn disabled: A must not act even if the store recovers. */
    gaming->next_seq=1;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==0&&state.gaming_dirty==0&&!pf_gs_is_favorite(gaming,id));

    pf_gs_init(gaming);
    fill_favorites(gaming,PF_GS_MAX_FAVORITES);
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==1);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES FULL"));
    pf_launcher_input(&state,PF_UP);
    draw(&state);
    CHECK(footer_is("ADD",0,"FAVORITES FULL"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==PF_GS_MAX_FAVORITES&&state.gaming_dirty==0);

    /* Removing still works when the store is at capacity. */
    pf_gs_init(gaming);
    fill_favorites(gaming,PF_GS_MAX_FAVORITES-1u);
    CHECK(pf_gs_set_favorite(gaming,id,1)==PF_GS_OK);
    CHECK(gaming->favorite_count==PF_GS_MAX_FAVORITES);
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==0);
    draw(&state);
    CHECK(favorite_reason_is(NULL));
    CHECK(footer_is("REMOVE",1,NULL));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.gaming_action_status==PF_GS_OK&&state.gaming_dirty==1);
    CHECK(gaming->favorite_count==PF_GS_MAX_FAVORITES-1u&&!pf_gs_is_favorite(gaming,id));

    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_save_error_text(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    state.gaming_save_status=PF_GS_READ_ONLY;
    pf_launcher_input(&state,PF_ACCEPT);
    draw(&state);
    for(int i=0;i<W*H;i++)ref_pixels[i]=0;
    pf_text_draw(&ref_surface,34,306,"FAVORITES NOT SAVED (READ_ONLY)",1,PF_COLOR_MUTED);
    int same=1;
    for(int y=306;y<306+PF_GLYPH_H;y++){
        for(int x=34;x<=604;x++){
            same&=(ref_pixels[y*W+x]==PF_COLOR_MUTED)==(pixels[y*W+x]==PF_COLOR_MUTED);
        }
    }
    CHECK(same);
    CHECK(!pf_text_is_fallback('_'));
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_filtered_list_uses_match(void){
    pf_catalog catalog;
    open_catalog(&catalog,"search-many.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    uint32_t first=state.matches[0];
    /* Independent walk: first record of the platform whose title contains 'b'. */
    uint32_t expected=catalog.count;
    for(uint32_t i=0;i<catalog.count&&expected==catalog.count;i++){
        pf_game game;
        char title[PF_CATALOG_MAX_STRING+1u];
        if(pf_catalog_get(&catalog,i,&game)&&game.system==state.platform
           &&pf_catalog_string(&catalog,game.title,title,sizeof title)
           &&(strchr(title,'b')||strchr(title,'B'))){
            expected=i;
        }
    }
    CHECK(expected<catalog.count&&expected!=first);
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_SEARCH);
    pf_launcher_input(&state,PF_RIGHT);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.query_length==1&&state.query[0]=='B');
    state.search_index=43;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    pf_launcher_input(&state,PF_ACCEPT);
    char want[PF_GS_MAX_GAME_ID+1u];
    char other[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&catalog,expected,want,sizeof want));
    CHECK(catalog_game_id(&catalog,first,other,sizeof other));
    CHECK(gaming->favorite_count==1&&pf_gs_is_favorite(gaming,want));
    CHECK(!pf_gs_is_favorite(gaming,other));
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_crlf_ids_disabled(void){
    pf_catalog catalog;
    open_catalog(&catalog,"details-ids.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL&&catalog.count==3);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    for(uint32_t row=1;row<=3;row++){
        pf_launcher state;
        char id[PF_GS_MAX_GAME_ID+1u];
        open_first_game(&catalog,&state,matches,gaming);
        state.game_index=row;
        CHECK(catalog_game_id(&catalog,state.matches[row-1u],id,sizeof id));
        int unsupported=strpbrk(id,"\r\n")!=NULL;
        CHECK(unsupported==(row<3u));
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        CHECK(state.details_focus==(unsupported?1u:0u));
        draw(&state);
        CHECK(favorite_reason_is(unsupported?"ID NOT SUPPORTED":NULL));
        pf_launcher_input(&state,PF_UP);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(state.gaming_action_status==PF_GS_OK);
        CHECK(state.gaming_dirty==(unsupported?0:1));
        CHECK(gaming->favorite_count==(unsupported?0u:1u));
        if(unsupported){
            CHECK(pf_gs_record_play(gaming,"game:v1:main:7:a.nes",PF_GS_SUCCESS)==PF_GS_OK);
            uint64_t after_play=gaming->revision;
            CHECK(after_play!=state.details_revision);
            draw(&state);
            CHECK(favorite_reason_is("ID NOT SUPPORTED"));
            CHECK(footer_is("ADD",0,"ID NOT SUPPORTED"));
            pf_launcher_input(&state,PF_ACCEPT);
            CHECK(state.gaming_action_status==PF_GS_OK);
            CHECK(state.gaming_dirty==0&&gaming->favorite_count==0u);
            CHECK(gaming->revision==after_play);
        }
        pf_gs_init(gaming);
    }
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_stale_empty_catalog_agrees(void){
    pf_catalog catalog;
    open_catalog(&catalog,"empty.pfc");
    pf_launcher stale={0};
    stale.catalog=&catalog;
    pf_launcher_input(&stale,PF_ACCEPT);
    draw(&stale);
    pf_launcher platforms=stale;
    draw(&platforms);
    uint32_t want=pf_surface_hash(&surface);
    CHECK(pf_launcher_screen(&platforms)==PF_SCREEN_PLATFORMS);
    stale.opened=6;
    stale.game_index=0;
    CHECK(pf_launcher_screen(&stale)==PF_SCREEN_PLATFORMS);
    draw(&stale);
    CHECK(pf_surface_hash(&surface)==want);
    stale.game_index=1;
    CHECK(pf_launcher_screen(&stale)==PF_SCREEN_PLATFORMS);
    draw(&stale);
    CHECK(pf_surface_hash(&surface)==want);
    pf_catalog_close(&catalog);
}

/* Round 2: a Details state whose platform no longer matches its record must not reach
 * the store with another platform's game. */
static void test_details_stale_platform_rejected(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    const unsigned platforms[]={4u,UINT32_MAX};
    for(size_t i=0;i<sizeof platforms/sizeof platforms[0];i++){
        pf_gs_init(gaming);
        pf_launcher state;
        open_first_game(&catalog,&state,matches,gaming);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.platform==0u);
        /* Details is bound to its game, not to the list state: a platform change keeps
         * showing, and acting on, the game on screen only. */
        state.platform=platforms[i];
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        pf_launcher_input(&state,PF_ACCEPT);
        char shown[PF_GS_MAX_GAME_ID+1u];
        CHECK(catalog_game_id(&catalog,0u,shown,sizeof shown));
        CHECK(gaming->favorite_count==1u&&pf_gs_is_favorite(gaming,shown));
    }
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_bufferless_later_record(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(gaming!=NULL);
    if(!gaming){
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state={0};
    state.catalog=&catalog;
    state.gaming=gaming;
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.matches==NULL);
    pf_launcher_input(&state,PF_RIGHT);
    pf_launcher_input(&state,PF_RIGHT);
    uint32_t row=state.game_index;
    CHECK(row>PF_LAUNCHER_PAGE_ROWS);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0);
    pf_launcher_input(&state,PF_ACCEPT);
    char want[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&catalog,state.first[0]+row-1u,want,sizeof want));
    CHECK(gaming->favorite_count==1u&&pf_gs_is_favorite(gaming,want));
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_focus_out_of_range(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==0);
    state.details_focus=7u;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==1u);
    CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
    /* A caller-set list row is ignored by Details and replaced on the way back. */
    state.game_index=catalog.count*4u;
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    pf_launcher_input(&state,PF_UP);
    pf_launcher_input(&state,PF_ACCEPT);
    char shown[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&catalog,0u,shown,sizeof shown));
    CHECK(gaming->favorite_count==1u&&pf_gs_is_favorite(gaming,shown));
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1u);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_invalid_count_unavailable(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    gaming->favorite_count=PF_GS_MAX_FAVORITES+1u;
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==1u);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    pf_launcher_input(&state,PF_UP);
    draw(&state);
    CHECK(footer_is("ADD",0,"FAVORITES UNAVAILABLE"));
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

/* Round 3: Details is bound to the record captured on entry and to the store validity seen
 * then; caller changes during the visit never let A act on something not displayed. */
static void test_details_buffer_removed_mid_visit(void){
    pf_catalog catalog;
    open_catalog(&catalog,"search-many.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    for(int variant=0;variant<2;variant++){
        pf_gs_init(gaming);
        pf_launcher state;
        open_first_game(&catalog,&state,matches,gaming);
        uint32_t unfiltered_first=state.matches[0];
        pf_launcher_input(&state,PF_UP);
        pf_launcher_input(&state,PF_ACCEPT);
        pf_launcher_input(&state,PF_RIGHT);
        pf_launcher_input(&state,PF_ACCEPT);
        state.search_index=43;
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1);
        uint32_t shown=state.matches[0];
        CHECK(shown!=unfiltered_first);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0);
        if(variant==0){
            state.matches=NULL;
        }else{
            state.match_capacity=1u;
        }
        /* The buffer change does not touch Details: A favorites the game on screen. */
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        pf_launcher_input(&state,PF_ACCEPT);
        char other[PF_GS_MAX_GAME_ID+1u];
        char shown_id[PF_GS_MAX_GAME_ID+1u];
        CHECK(catalog_game_id(&catalog,unfiltered_first,other,sizeof other));
        CHECK(catalog_game_id(&catalog,shown,shown_id,sizeof shown_id));
        CHECK(!pf_gs_is_favorite(gaming,other)&&pf_gs_is_favorite(gaming,shown_id));
        CHECK(gaming->favorite_count==1u&&state.gaming_dirty==1);
    }
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_store_repair_mid_visit(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    gaming->favorite_count=PF_GS_MAX_FAVORITES+1u;
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==1u);
    pf_launcher_input(&state,PF_UP);
    gaming->favorite_count=0u;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    /* Re-entry re-evaluates the repaired store. */
    pf_launcher_input(&state,PF_BACK);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==0u);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==1u&&state.gaming_dirty==1);
    /* A store that turns invalid during the visit stays latched after the caller repairs it. */
    pf_gs_init(gaming);
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.details_focus==0u);
    gaming->favorite_count=PF_GS_MAX_FAVORITES+1u;
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    CHECK(footer_is("ADD",0,"FAVORITES UNAVAILABLE"));
    pf_launcher_input(&state,PF_ACCEPT);
    gaming->favorite_count=0u;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_stale_recovers_to_games(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    const pf_action actions[]={PF_BACK,PF_ACCEPT,PF_UP};
    for(size_t i=0;i<sizeof actions/sizeof actions[0];i++){
        pf_gs_init(gaming);
        pf_launcher state;
        open_first_game(&catalog,&state,matches,gaming);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        /* Another ROM root makes the bound game another Q07 game: Details is stale. */
        state.rom_root_id="sd2";
        /* The first action on a stale Details only falls back to Games, on the bound
         * game's row. */
        pf_launcher_input(&state,actions[i]);
        CHECK(state.opened==2&&pf_launcher_screen(&state)==PF_SCREEN_GAMES);
        CHECK(state.platform==0u&&state.game_index==1u);
        CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
        /* That row reopens Details, now for the sd2 game. */
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        pf_launcher_input(&state,PF_UP);
        pf_launcher_input(&state,PF_ACCEPT);
        pf_game game;
        char path[PF_CATALOG_MAX_STRING+1u];
        char want[PF_GS_MAX_GAME_ID+1u];
        CHECK(pf_catalog_get(&catalog,0u,&game));
        CHECK(pf_catalog_string(&catalog,game.path,path,sizeof path));
        CHECK(pf_storage_game_id("sd2",game.system,path,strlen(path),want,sizeof want)
              ==PF_STORAGE_OK);
        CHECK(gaming->favorite_count==1u&&pf_gs_is_favorite(gaming,want));
    }
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_latched_error_at_capacity(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        return;
    }
    pf_gs_init(gaming);
    fill_favorites(gaming,PF_GS_MAX_FAVORITES);
    pf_launcher state;
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    state.gaming_action_status=PF_GS_INVALID;
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    /* LEFT/RIGHT are not Details actions. */
    pf_gs_init(gaming);
    open_first_game(&catalog,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    pf_launcher before=state;
    pf_launcher_input(&state,PF_LEFT);
    pf_launcher_input(&state,PF_RIGHT);
    CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
    CHECK(state.details_focus==before.details_focus&&state.opened==before.opened);
    free(matches);
    free(gaming);
    pf_catalog_close(&catalog);
}

static void test_details_catalog_refresh(void){
    pf_catalog browser;
    pf_catalog golden;
    open_catalog(&browser,"browser.pfc");
    open_catalog(&golden,"golden.pfc");
    uint32_t *matches=calloc(browser.count,sizeof *matches);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(matches!=NULL&&gaming!=NULL&&golden.count<=browser.count);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&golden);
        pf_catalog_close(&browser);
        return;
    }
    pf_gs_init(gaming);
    pf_launcher state;
    open_first_game(&browser,&state,matches,gaming);
    pf_launcher_input(&state,PF_BACK);
    for(int i=0;i<4;i++){
        pf_launcher_input(&state,PF_DOWN);
    }
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.platform==4u);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==15u);
    /* The caller swaps in a catalog where the platform starts at another record. */
    state.catalog=&golden;
    state.indexed=0;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    CHECK(state.platform==4u&&state.game_index==1u);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==5u);
    /* Same record index, different game: the swap is caught by the path, not the index. */
    open_first_game(&browser,&state,matches,gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==0u);
    char shown[PF_GS_MAX_GAME_ID+1u];
    char swapped[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&browser,0u,shown,sizeof shown));
    CHECK(catalog_game_id(&golden,0u,swapped,sizeof swapped));
    CHECK(strcmp(shown,swapped)!=0);
    state.catalog=&golden;
    state.indexed=0;
    CHECK(pf_launcher_screen(&state)!=PF_SCREEN_DETAILS);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(gaming->favorite_count==0u&&state.gaming_dirty==0);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    /* A Games row that no longer maps to this platform offers no Details. */
    open_first_game(&browser,&state,matches,gaming);
    state.platform=4u;
    draw(&state);
    CHECK(footer_is("DETAILS",0,"UNREADABLE ENTRY"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(state.opened==2&&pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    free(matches);
    free(gaming);
    pf_catalog_close(&golden);
    pf_catalog_close(&browser);
}

static void test_games_footer_offers_details(void){
    pf_catalog catalog;
    open_catalog(&catalog,"browser.pfc");
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    CHECK(matches!=NULL);
    if(!matches){
        pf_catalog_close(&catalog);
        return;
    }
    pf_launcher state;
    open_first_game(&catalog,&state,matches,NULL);
    draw(&state);
    CHECK(footer_is("DETAILS",1,NULL));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    free(matches);
    pf_catalog_close(&catalog);
}

/* Review round 4: Details is bound to the full Q07 identity of the game it was opened on,
 * the store as seen on entry, and the parent row it came from. */
typedef struct {
    pf_catalog catalog;
    uint32_t *matches;
    pf_gaming_state *gaming;
} details_env;
static int details_env_open(details_env *e,const char *name){
    open_catalog(&e->catalog,name);
    e->matches=calloc(e->catalog.count?e->catalog.count:1u,sizeof *e->matches);
    e->gaming=malloc(sizeof *e->gaming);
    CHECK(e->matches!=NULL&&e->gaming!=NULL);
    if(!e->matches||!e->gaming){
        free(e->matches);
        free(e->gaming);
        pf_catalog_close(&e->catalog);
        return 0;
    }
    pf_gs_init(e->gaming);
    return 1;
}
static void details_env_close(details_env *e){
    free(e->matches);
    free(e->gaming);
    pf_catalog_close(&e->catalog);
}
/* Platforms, SEARCH ALL GAMES, global search, B: unfiltered Global Results. */
static void open_global_results(details_env *e,pf_launcher *state){
    *state=(pf_launcher){0};
    state->catalog=&e->catalog;
    state->matches=e->matches;
    state->match_capacity=e->catalog.count;
    state->gaming=e->gaming;
    press(state,"AUAB");
    CHECK(pf_launcher_screen(state)==PF_SCREEN_GLOBAL_RESULTS);
}

static void test_details_identity_root_swap(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    /* Same record and path, other ROM root: a different Q07 game. */
    state.rom_root_id="sd2";
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(e.gaming->favorite_count==0u&&state.gaming_dirty==0);
    /* The bound game is gone (no row has its identity): the first readable row. */
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1u);
    details_env_close(&e);
}

static void test_details_store_changed_outside(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    char id[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&e.catalog,0u,id,sizeof id));
    fill_favorites(e.gaming,PF_GS_MAX_FAVORITES);
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES FULL"));
    /* Freeing a slot outside Details does not enable a row shown disabled. */
    CHECK(pf_gs_set_favorite(e.gaming,"game:v1:main:0:fill/0000.zip",0)==PF_GS_OK);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    state.details_focus=0u;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(e.gaming->favorite_count==PF_GS_MAX_FAVORITES-1u&&state.gaming_dirty==0);
    /* Re-entry shows the store as it is now. */
    press(&state,"BA");
    draw(&state);
    CHECK(favorite_reason_is(NULL)&&state.details_focus==0u);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(e.gaming->favorite_count==PF_GS_MAX_FAVORITES&&state.gaming_dirty==1);
    /* Removal at capacity, and undoing it, stay available in the same visit. */
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(!pf_gs_is_favorite(e.gaming,id));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_gs_is_favorite(e.gaming,id)&&e.gaming->favorite_count==PF_GS_MAX_FAVORITES);
    /* Membership changed outside Details with the count unchanged. */
    state.gaming_dirty=0;
    CHECK(pf_gs_set_favorite(e.gaming,id,0)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(e.gaming,"game:v1:main:0:fill/0000.zip",1)==PF_GS_OK);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(!pf_gs_is_favorite(e.gaming,id)&&state.gaming_dirty==0);
    /* Over capacity set and repaired between two actions, with an action in between. */
    pf_gs_init(e.gaming);
    press(&state,"BA");
    e.gaming->favorite_count=PF_GS_MAX_FAVORITES+1u;
    pf_launcher_input(&state,PF_ACCEPT);
    e.gaming->favorite_count=0u;
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(e.gaming->favorite_count==0u&&state.gaming_dirty==0);
    details_env_close(&e);
}

static void test_details_restored_without_notification(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    pf_launcher_input(&state,PF_ACCEPT);
    draw(&state);
    CHECK(state.details_focus==0u&&favorite_reason_is(NULL));
    CHECK(pf_gs_set_favorite(e.gaming,state.details_id,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(e.gaming,state.details_id,0)==PF_GS_OK);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(e.gaming->favorite_count==0u&&state.gaming_dirty==0);
    press(&state,"BA");
    draw(&state);
    CHECK(state.details_focus==0u&&favorite_reason_is(NULL));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_gs_is_favorite(e.gaming,state.details_id)&&state.gaming_dirty==1);
    details_env_close(&e);
}

static void test_details_back_restores_bound_row(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DDA");
    state.game_index=0u;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==3u);
    open_global_results(&e,&state);
    press(&state,"DDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==1u);
    state.global_index=0u;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_index==2u);
    details_env_close(&e);
}

/* The last pool string is the path of record 2: with the pool one byte short its title
 * still reads but its path does not, so the row is unreadable everywhere. */
static void test_details_unreadable_path_row(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    e.catalog.size--;
    pf_game game;
    char text[PF_CATALOG_MAX_STRING+1u];
    CHECK(pf_catalog_get(&e.catalog,2u,&game));
    CHECK(pf_catalog_string(&e.catalog,game.title,text,sizeof text));
    CHECK(!pf_catalog_string(&e.catalog,game.path,text,sizeof text));
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DD");
    CHECK(state.game_index==3u);
    draw(&state);
    CHECK(footer_is("DETAILS",0,"UNREADABLE ENTRY"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    open_global_results(&e,&state);
    press(&state,"DDD");
    CHECK(state.global_index==3u);
    draw(&state);
    CHECK(footer_is("DETAILS",0,"UNREADABLE ENTRY"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
    details_env_close(&e);
}

/* Caller-set state never stretches the binding: an unterminated ID is cut, and a stale
 * Details opened from a result falls back to Global Results even with global_scope off. */
static void test_details_caller_state(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_global_results(&e,&state);
    pf_launcher_input(&state,PF_DOWN);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.global_parent);
    uint32_t row=state.global_index;
    memset(state.details_id,'x',sizeof state.details_id);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
    /* The fallback consumes the action and lands on the bound row. */
    pf_launcher_input(&state,PF_DOWN);
    CHECK(state.details_id[sizeof state.details_id-1u]=='\0');
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_index==row);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.global_parent);
    state.global_scope=0;
    state.rom_root_id="sd2";
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_scope==1);
    CHECK(state.global_index==row&&state.gaming_dirty==0);
    details_env_close(&e);
}

/* Catalog patching for tests: copy the open file's bytes, patch the copy, then swap it in
 * under the open handle (the reader validated only at open). Header 16 bytes, then 16 per
 * record: system, rank, title, path (u32 LE). */
enum { REC_TITLE=2u, REC_PATH=3u };
static size_t catalog_bytes(details_env *e,unsigned char *bytes,size_t capacity){
    CHECK(fseek(e->catalog.file,0,SEEK_SET)==0);
    size_t size=fread(bytes,1,capacity,e->catalog.file);
    CHECK(size==(size_t)e->catalog.pool+e->catalog.size&&size<capacity);
    return size;
}
static void set_record_field(unsigned char *bytes,uint32_t record,unsigned field,
                             uint32_t value){
    for(unsigned k=0;k<4u;k++){
        bytes[16u+record*16u+field*4u+k]=(unsigned char)(value>>(8u*k));
    }
}
static int install_catalog_bytes(details_env *e,const unsigned char *bytes,size_t size){
    FILE *swapped=tmpfile();
    CHECK(swapped&&fwrite(bytes,1,size,swapped)==size);
    if(!swapped){
        return 0;
    }
    fclose(e->catalog.file);
    e->catalog.file=swapped;
    return 1;
}

/* A record whose title no longer reads (catalog file swapped under the open handle) is
 * unreadable even though its path reads: footer off, A inert, Details never opens, in
 * Games and in Global Results; an open Details on it falls back. */
static void test_details_unreadable_title_row(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==1u);
    unsigned char bytes[256];
    size_t size=catalog_bytes(&e,bytes,sizeof bytes);
    /* Record 1: title -> last pool byte, now not NUL (record 2's path loses its NUL
     * too). Record 1's path, system and ID stay exactly as they were. */
    uint32_t title=e.catalog.size-1u;
    set_record_field(bytes,1u,REC_TITLE,title);
    bytes[e.catalog.pool+title]='x';
    if(!install_catalog_bytes(&e,bytes,size)){
        details_env_close(&e);
        return;
    }
    pf_game game;
    char text[PF_CATALOG_MAX_STRING+1u];
    CHECK(pf_catalog_get(&e.catalog,1u,&game)&&game.title==title&&game.path==45u);
    CHECK(!pf_catalog_string(&e.catalog,game.title,text,sizeof text));
    CHECK(pf_catalog_string(&e.catalog,game.path,text,sizeof text));
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.gaming_dirty==0);
    CHECK(e.gaming->favorite_count==0u);
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"D");
    CHECK(state.game_index==2u);
    draw(&state);
    CHECK(footer_is("DETAILS",0,"UNREADABLE ENTRY"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
    open_global_results(&e,&state);
    press(&state,"DD");
    CHECK(state.global_index==2u);
    draw(&state);
    CHECK(footer_is("DETAILS",0,"UNREADABLE ENTRY"));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.opened==4);
    /* No hidden Details swallows the next action. */
    pf_launcher_input(&state,PF_UP);
    CHECK(state.global_index==1u);
    details_env_close(&e);
}

/* B finds the bound game by identity in the refreshed parent list: the row it moved to,
 * else the first readable row - never the row of its old record index. */
static void test_details_back_finds_bound_game(void){
    for(int global=0;global<=1;global++){
        for(int gone=0;gone<=1;gone++){
            details_env e;
            if(!details_env_open(&e,"details-ids.pfc")){
                return;
            }
            pf_launcher state;
            if(global){
                open_global_results(&e,&state);
                press(&state,"DDD");
            }else{
                open_first_game(&e.catalog,&state,e.matches,e.gaming);
                press(&state,"DD");
            }
            pf_launcher_input(&state,PF_ACCEPT);
            CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
            char bound[PF_GS_MAX_GAME_ID+1u];
            memcpy(bound,state.details_id,sizeof bound);
            unsigned char bytes[256];
            size_t size=catalog_bytes(&e,bytes,sizeof bytes);
            if(gone){
                /* Record 2 now names record 0's title as its path: the game is gone. */
                set_record_field(bytes,2u,REC_PATH,0u);
            }else{
                /* Records 1 and 2 trade places: the bound game is now row 2. */
                unsigned char swap[16];
                memcpy(swap,bytes+16u+16u,16u);
                memcpy(bytes+16u+16u,bytes+16u+32u,16u);
                memcpy(bytes+16u+32u,swap,16u);
            }
            if(!install_catalog_bytes(&e,bytes,size)){
                details_env_close(&e);
                return;
            }
            pf_launcher_input(&state,PF_BACK);
            const uint32_t want=gone?1u:2u;
            if(global){
                CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
                CHECK(state.global_index==want);
            }else{
                CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==want);
            }
            pf_launcher_input(&state,PF_ACCEPT);
            CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
            if(!gone){
                CHECK(state.details_record==1u&&!strcmp(state.details_id,bound));
            }
            details_env_close(&e);
        }
    }
}

/* B matches the bound game by system and path: the same path on another system is a
 * different game and never takes the focus. */
static void test_details_back_ignores_other_system(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    pf_launcher state;
    open_global_results(&e,&state);
    press(&state,"DDDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
    unsigned char bytes[256];
    size_t size=catalog_bytes(&e,bytes,sizeof bytes);
    set_record_field(bytes,2u,REC_PATH,0u);
    set_record_field(bytes,1u,0u,1u);
    set_record_field(bytes,1u,REC_PATH,75u);
    if(install_catalog_bytes(&e,bytes,size)){
        pf_launcher_input(&state,PF_BACK);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_index==1u);
    }
    details_env_close(&e);
}

/* B returns to the Games list Details was opened from: platform and platform filter as
 * on entry, even if the caller changed them during the visit. */
static void test_details_back_restores_games_context(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    /* Platform search "A", back to the filtered Games list. */
    press(&state,"YAB");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.query_length==1u);
    CHECK(state.query[0]=='A'&&!state.global_scope);
    const uint32_t filtered=state.match_count;
    CHECK(filtered>=3u);
    const unsigned platform=state.platform;
    unsigned other=platform;
    for(unsigned p=0;p<PF_CATALOG_SYSTEM_COUNT;p++){
        if(p!=platform&&state.counts[p]>0u){
            other=p;
            break;
        }
    }
    CHECK(other!=platform);
    press(&state,"DDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
    char bound[PF_GS_MAX_GAME_ID+1u];
    memcpy(bound,state.details_id,sizeof bound);
    state.platform=other;
    state.platform_index=other+1u;
    memcpy(state.query,"ZZ",3);
    state.query_length=2u;
    state.hide_other_languages=1;
    state.global_scope=1;
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.platform==platform);
    CHECK(state.platform_index==platform+1u&&state.game_index==3u);
    CHECK(state.query_length==1u&&state.query[0]=='A'&&state.hide_other_languages==0);
    CHECK(!state.global_scope&&state.match_count==filtered);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&!strcmp(state.details_id,bound));
    /* A saved filter without its terminator is restored terminated. */
    memset(state.details_query,'x',sizeof state.details_query);
    state.details_query_length=0u;
    pf_launcher_input(&state,PF_BACK);
    CHECK(state.query[sizeof state.query-1u]=='\0'&&state.query_length==0u);
    details_env_close(&e);
}

/* Two rows may share an ID (the catalog accepts duplicate paths): B returns to the row
 * Details was opened from, not to the first row with that ID. */
static void test_details_back_duplicate_ids(void){
    for(int global=0;global<=1;global++){
        details_env e;
        if(!details_env_open(&e,"details-ids.pfc")){
            return;
        }
        unsigned char bytes[256];
        size_t size=catalog_bytes(&e,bytes,sizeof bytes);
        set_record_field(bytes,2u,REC_PATH,45u);
        if(!install_catalog_bytes(&e,bytes,size)){
            details_env_close(&e);
            return;
        }
        pf_launcher state;
        if(global){
            open_global_results(&e,&state);
            press(&state,"DDD");
        }else{
            open_first_game(&e.catalog,&state,e.matches,e.gaming);
            press(&state,"DD");
        }
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
        pf_launcher_input(&state,PF_BACK);
        CHECK((global?state.global_index:state.game_index)==3u);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
        details_env_close(&e);
    }
}

/* A reload can put a duplicate of the bound game on the saved row: B prefers the bound
 * record, found by key, over another record with the same ID. */
static void test_details_back_duplicate_moved(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    unsigned char bytes[256];
    size_t size=catalog_bytes(&e,bytes,sizeof bytes);
    set_record_field(bytes,2u,REC_PATH,45u);
    if(!install_catalog_bytes(&e,bytes,size)){
        details_env_close(&e);
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==1u);
    /* Record 0 moves to another platform: records 1 and 2 become rows 1 and 2. */
    size=catalog_bytes(&e,bytes,sizeof bytes);
    set_record_field(bytes,0u,0u,1u);
    if(install_catalog_bytes(&e,bytes,size)){
        state.indexed=0;
        pf_launcher_input(&state,PF_BACK);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.game_index==1u);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==1u);
    }
    details_env_close(&e);
}

/* Without a Q07 ID the identity still includes the ROM root: another root, or the same
 * root string changed in place, makes Details stale. */
static void test_details_fallback_root_change(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    static const char *const roots[]={"other:root","bad:root"};
    for(size_t i=0;i<2u;i++){
        char root[]="bad:root";
        pf_launcher state;
        open_first_game(&e.catalog,&state,e.matches,e.gaming);
        state.rom_root_id=root;
        press(&state,"DDA");
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&!state.details_id_ok);
        if(i==0u){
            state.rom_root_id=roots[0];
        }else{
            root[7]='x';
        }
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
        pf_launcher_input(&state,PF_ACCEPT);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.gaming_dirty==0);
    }
    details_env_close(&e);
}

/* The notification also forgets the entry store, so a caller may free a replaced store
 * after reporting it; FAVORITE stays unavailable until re-entry. */
static void test_details_notification_releases_store(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    press(&state,"DDA");
    CHECK(state.details_store==e.gaming);
    pf_launcher_gaming_changed(&state);
    CHECK(state.details_store==NULL);
    draw(&state);
    CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
    press(&state,"BA");
    CHECK(state.details_store==e.gaming&&state.details_focus==0u);
    details_env_close(&e);
}

/* An ID the store cannot represent (invalid ROM root) still binds Details to its game:
 * another game at the bound record makes Details stale. */
static void test_details_unrepresentable_identity(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    pf_launcher state;
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    state.rom_root_id="bad:root";
    press(&state,"DDA");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
    draw(&state);
    CHECK(favorite_reason_is("ID NOT SUPPORTED"));
    unsigned char bytes[256];
    size_t size=catalog_bytes(&e,bytes,sizeof bytes);
    unsigned char original[256];
    memcpy(original,bytes,size);
    set_record_field(bytes,2u,REC_PATH,45u);
    if(install_catalog_bytes(&e,bytes,size)){
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES);
        pf_launcher_input(&state,PF_DOWN);
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_GAMES&&state.gaming_dirty==0);
    }
    /* Same path on another system is another game too. */
    if(install_catalog_bytes(&e,original,size)){
        CHECK(state.game_index==1u);
        press(&state,"DDA");
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==2u);
        memcpy(bytes,original,size);
        set_record_field(bytes,2u,0u,1u);
        if(install_catalog_bytes(&e,bytes,size)){
            CHECK(pf_launcher_screen(&state)!=PF_SCREEN_DETAILS);
        }
    }
    details_env_close(&e);
}

/* FAVORITE is never more available than on entry: a store attached, invalid on entry, or
 * changed and restored during the visit (reported with pf_launcher_gaming_changed) stays
 * unavailable until re-entry. */
static void test_details_store_identity(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    pf_launcher state;
    for(int c=0;c<3;c++){
        pf_gs_init(e.gaming);
        open_first_game(&e.catalog,&state,e.matches,c?e.gaming:NULL);
        if(c==1){
            e.gaming->next_seq=0u;
        }
        press(&state,"DDA");
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
        if(c==0){
            draw(&state);
            CHECK(favorite_reason_is("FAVORITES NOT CONFIGURED")&&state.details_focus==1u);
            state.gaming=e.gaming;
        }else if(c==1){
            CHECK(state.details_focus==1u);
            e.gaming->next_seq=1u;
        }else{
            CHECK(state.details_focus==0u);
            e.gaming->favorite_count=PF_GS_MAX_FAVORITES+1u;
            e.gaming->favorite_count=0u;
            pf_launcher_gaming_changed(&state);
        }
        draw(&state);
        CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
        press(&state,"UA");
        CHECK(e.gaming->favorite_count==0u&&state.gaming_dirty==0);
        press(&state,"BA");
        CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_focus==0u);
        draw(&state);
        CHECK(favorite_reason_is(NULL));
    }
    /* Another valid store, identical to the entry one, is still not the store shown. */
    pf_gaming_state *other=malloc(sizeof *other);
    CHECK(other!=NULL);
    if(other){
        pf_gs_init(e.gaming);
        pf_gs_init(other);
        open_first_game(&e.catalog,&state,e.matches,e.gaming);
        press(&state,"DDA");
        CHECK(state.details_focus==0u);
        state.gaming=other;
        draw(&state);
        CHECK(favorite_reason_is("FAVORITES UNAVAILABLE"));
        press(&state,"UA");
        CHECK(other->favorite_count==0u&&state.gaming_dirty==0);
        free(other);
    }
    /* Outside Details the notification changes nothing. */
    pf_gs_init(e.gaming);
    open_first_game(&e.catalog,&state,e.matches,e.gaming);
    pf_launcher_gaming_changed(&state);
    press(&state,"DDA");
    CHECK(state.details_focus==0u);
    details_env_close(&e);
}

/* A Details that turns stale while the catalog is detached consumes the action before any
 * dispatch: nothing moves on Home, Mode or a list. */
static void test_details_stale_consumes_before_dispatch(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    static const pf_action actions[]={PF_ACCEPT,PF_BACK,PF_DOWN,PF_RIGHT};
    for(int global=0;global<=1;global++){
        for(size_t i=0;i<sizeof actions/sizeof actions[0];i++){
            pf_launcher state;
            if(global){
                open_global_results(&e,&state);
                press(&state,"D");
            }else{
                open_first_game(&e.catalog,&state,e.matches,e.gaming);
            }
            pf_launcher_input(&state,PF_ACCEPT);
            CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS);
            state.catalog=NULL;
            const pf_screen pre=pf_launcher_screen(&state);
            const unsigned selected=state.selected;
            pf_launcher_input(&state,actions[i]);
            CHECK(pf_launcher_screen(&state)==pre&&state.selected==selected);
        }
    }
    details_env_close(&e);
}

/* A on a global result opens its Details; B returns to the same result and query. */
static void test_global_result_opens_details(void){
    details_env e;
    if(!details_env_open(&e,"browser.pfc")){
        return;
    }
    pf_launcher state;
    open_global_results(&e,&state);
    press(&state,"YAB");
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.match_count>1u);
    press(&state,"DD");
    uint32_t record=e.matches[1];
    uint32_t matches=state.match_count;
    draw(&state);
    CHECK(footer_is("DETAILS",1,NULL));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_DETAILS&&state.details_record==record);
    char id[PF_GS_MAX_GAME_ID+1u];
    CHECK(catalog_game_id(&e.catalog,record,id,sizeof id));
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_gs_is_favorite(e.gaming,id)&&state.gaming_dirty==1);
    pf_launcher_input(&state,PF_BACK);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
    CHECK(state.global_index==2u&&state.match_count==matches);
    CHECK(state.query_length==1u&&state.query[0]=='A');
    /* A stale Details opened from a result falls back to the results, consuming A. */
    pf_launcher_input(&state,PF_ACCEPT);
    state.rom_root_id="sd2";
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS);
    pf_launcher_input(&state,PF_ACCEPT);
    CHECK(pf_launcher_screen(&state)==PF_SCREEN_GLOBAL_RESULTS&&state.global_index==1u);
    CHECK(pf_gs_is_favorite(e.gaming,id)&&e.gaming->favorite_count==1u);
    details_env_close(&e);
}

/* A duplicate PFC1 identity contributes one saved row, bound to its first record.
 * If the title later stops reading, the row can neither open Details nor remove the ID. */
static void test_saved_duplicate_and_title(void){
    details_env e;
    if(!details_env_open(&e,"details-ids.pfc")){
        return;
    }
    static pf_launcher_saved_list list;
    pf_launcher state={0};
    state.catalog=&e.catalog;
    state.gaming=e.gaming;
    state.saved_list=&list;
    unsigned char bytes[256];
    size_t size=catalog_bytes(&e,bytes,sizeof bytes);
    pf_game game;
    CHECK(pf_catalog_get(&e.catalog,2,&game));
    set_record_field(bytes,1,REC_PATH,game.path);
    if(install_catalog_bytes(&e,bytes,size)){
        const char *id="game:v1:main:0:ARCADE/plain.zip";
        CHECK(pf_gs_set_favorite(e.gaming,id,1)==PF_GS_OK);
        CHECK(pf_gs_set_favorite(e.gaming,"game:v1:other:0:absent",1)==PF_GS_OK);
        press(&state,"AUUAA");
        CHECK(state.opened==6&&state.details_record==1u&&!strcmp(state.details_id,id));
        press(&state,"B");
        CHECK(list.count==2&&list.records[1]==UINT32_MAX&&state.saved_index==0);
        set_record_field(bytes,1,REC_TITLE,UINT32_MAX);
        if(install_catalog_bytes(&e,bytes,size)){
            draw(&state);
            CHECK(px(26,453)==BORDER);
            press(&state,"A");
            CHECK(state.opened==7&&!state.confirm_remove&&!state.gaming_dirty);
        }
    }
    details_env_close(&e);
}

static uint32_t frame_hash(const char *catalog,const char *actions){
    pf_catalog c={0};
    pf_launcher s={0};
    static pf_launcher_saved_list list;
    pf_gaming_state *gaming=NULL;
    if(strcmp(catalog,"-")){
        open_catalog(&c,catalog);
        s.catalog=&c;
        if(c.count>0){
            s.matches=calloc(c.count,sizeof *s.matches);
            if(s.matches){
                s.match_capacity=c.count;
            }
        }
    }
    if(strcmp(actions,"-")){
        for(const char *p=actions;*p;p++){
            const char *map="UDLRABYQW", *hit=strchr(map,*p);
            if (apps_snap(&s, *p)) {
                continue;
            }
            if(strchr("IMES",*p)){
                if(!gaming||!saved_seed(&s,*p)){
                    exit(2);
                }
                pf_launcher_gaming_changed(&s);
                continue;
            }
            if(*p=='G'){
                gaming=malloc(sizeof *gaming);
                CHECK(gaming!=NULL);
                if(gaming){
                    pf_gs_init(gaming);
                    s.gaming=gaming;
                    s.saved_list=&list;
                    pf_launcher_gaming_changed(&s);
                }
            }else if(*p=='T'){
                s.gaming_save_status=PF_GS_READ_ONLY;
            }else if(*p=='V'){
                s.match_capacity=15;
            }else if(hit){
                pf_launcher_input(&s,(pf_action)(hit-map));
            }else{
                CHECK(0);
            }
        }
    }
    draw(&s);
    free(s.matches);
    free(gaming);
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
    test_connected_opt_in();
    test_counts();
    test_platform_navigation();
    test_game_navigation();
    test_new_global_fields_normalization();
    test_platform_left_right_compatibility();
    test_base_navigation_reference();
    test_bounds();
    test_existing_normalization_compatibility();
    test_navigation_backstack_differential();
    test_alignment();
    test_titles();
    test_empty_catalog();
    test_unreadable_entry();
    test_search_matching("golden.pfc");
    test_search_matching("search-many.pfc");
    test_global_matching("golden.pfc");
    test_global_matching("browser.pfc");
    test_global_matching("search-many.pfc");
    test_global_navigation();
    test_global_result_boundaries();
    test_global_buffer_and_shortcuts();
    test_global_capacity_platform_row();
    test_global_query_survives_platform_search();
    test_result_games_normalization();
    test_platform_page_prev_tool_row();
    test_search_shortcut_noops_keep_query();
    test_global_search_shortcut_noops_keep_query();
    test_global_subtitle_and_indicator_minimum();
    test_page_indicator();
    test_search_navigation();
    test_search_edit_and_scope();
    test_no_match_return_focus();
    test_filtered_paging();
    test_search_buffer_and_empty();
    test_normalize_fuzz();
    test_unreadable_search_semantics();
    test_details_navigation_and_favorite();
    test_details_game_id_limit();
    test_details_edges_and_inert_play();
    test_details_title_fits();
    test_details_action_status_resets_on_entry();
    test_details_invalid_index_normalizes_to_games();
    test_details_reason_text();
    test_details_save_error_text();
    test_details_filtered_list_uses_match();
    test_details_crlf_ids_disabled();
    test_details_stale_empty_catalog_agrees();
    test_games_footer_offers_details();
    test_details_identity_root_swap();
    test_details_store_changed_outside();
    test_details_restored_without_notification();
    test_details_back_restores_bound_row();
    test_details_unreadable_path_row();
    test_details_unreadable_title_row();
    test_details_back_finds_bound_game();
    test_details_back_ignores_other_system();
    test_details_back_restores_games_context();
    test_details_back_duplicate_ids();
    test_details_back_duplicate_moved();
    test_details_fallback_root_change();
    test_details_notification_releases_store();
    test_details_unrepresentable_identity();
    test_details_store_identity();
    test_details_stale_consumes_before_dispatch();
    test_details_caller_state();
    test_global_result_opens_details();
    test_details_stale_platform_rejected();
    test_details_bufferless_later_record();
    test_details_focus_out_of_range();
    test_details_invalid_count_unavailable();
    test_details_buffer_removed_mid_visit();
    test_details_store_repair_mid_visit();
    test_details_stale_recovers_to_games();
    test_details_latched_error_at_capacity();
    test_details_catalog_refresh();
    test_saved_duplicate_and_title();
    test_frames(0);
    CHECK(checks_frames>=12);
    printf("launcher-search-coverage: query/filter cases=%lu keyboard/action cases=%lu "
           "normalize fuzz iterations=2000\n",
           (unsigned long)search_query_cases,(unsigned long)search_navigation_cases);
    printf("launcher-global-coverage: reference query/filter sets=%u catalogs=3 "
           "query lengths=31/32/33\n",global_match_cases);
    printf("launcher-test: %d failure(s), %d frame hash(es)\n",failures,checks_frames);
    return failures?1:0;
}