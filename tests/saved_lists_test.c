#include "pf_launcher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static unsigned pairs;
#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr,"FAIL %s:%d %s\n",__func__,__LINE__,#test); \
        failures++; \
    } \
} while (0)

static pf_gaming_state store;
static pf_gaming_state replacement;
static pf_launcher_saved_list scratch;
static pf_launcher_saved_list fresh;
static uint32_t matches[20];
static pf_catalog catalog;
static const char first[]="game:v1:main:0:MAME/pixelrun.zip";
static const char second[]="game:v1:main:0:roms/MAME/pixelrun.zip";
static const char comet[]="game:v1:main:1:ATARI/Comet Field (USA).a26";
static const char missing[]="game:v1:other:0:MAME/pixelrun.zip";

static void press(pf_launcher *state,const char *keys){
    const char *actions="UDLRABYQW";
    for (;*keys;keys++){
        pf_launcher_input(state,(pf_action)(strchr(actions,*keys)-actions));
    }
}

static pf_launcher start(void){
    pf_launcher s={0};
    s.catalog=&catalog;
    s.matches=matches;
    s.match_capacity=catalog.count;
    s.gaming=&store;
    s.saved_list=&scratch;
    pf_gs_init(&store);
    memset(&scratch,0,sizeof scratch);
    return s;
}

static void test_favorites(void){
    pf_launcher s=start();
    CHECK(pf_gs_set_favorite(&store,first,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&store,second,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&store,missing,1)==PF_GS_OK);
    press(&s,"AUUA");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_FAVORITES);
    CHECK(s.saved_index==0&&scratch.count==3);
    press(&s,"DA");
    CHECK(s.opened==6&&!strcmp(s.details_id,second));
    s.platform=9;
    s.saved_index=0;
    press(&s,"B");
    CHECK(s.opened==7&&s.saved_index==1);
    press(&s,"AAB");
    CHECK(s.opened==7&&s.saved_index==1&&!strcmp(s.saved_focus_id,missing));
    CHECK(scratch.count==2&&!pf_gs_is_favorite(&store,second));
    press(&s,"A");
    CHECK(s.opened==7&&s.confirm_remove&&pf_gs_is_favorite(&store,missing));
    press(&s,"B");
    CHECK(s.opened==7&&!s.confirm_remove&&scratch.count==2);
    press(&s,"A");
    CHECK(pf_gs_set_favorite(&store,second,1)==PF_GS_OK);
    pf_launcher_gaming_changed(&s);
    CHECK(!s.confirm_remove&&s.saved_index==2&&!strcmp(s.saved_focus_id,missing));
    s.gaming_dirty=0;
    press(&s,"AA");
    CHECK(s.gaming_dirty&&s.saved_index==1&&scratch.count==2);
    CHECK(!pf_gs_is_favorite(&store,missing)&&pf_gs_is_favorite(&store,second));
    press(&s,"BB");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_HOME);
}

static void test_recent(void){
    pf_launcher s=start();
    CHECK(pf_gs_record_play(&store,first,PF_GS_SUCCESS)==PF_GS_OK);
    CHECK(pf_gs_record_play(&store,missing,PF_GS_SUCCESS)==PF_GS_OK);
    CHECK(pf_gs_record_play(&store,second,PF_GS_FAILED)==PF_GS_OK);
    press(&s,"AUA");
    CHECK(s.opened==8&&scratch.count==2&&!strcmp(s.saved_focus_id,missing));
    press(&s,"A");
    CHECK(s.opened==8&&!s.confirm_remove&&!s.gaming_dirty);
    press(&s,"DA");
    CHECK(s.opened==6&&!strcmp(s.details_id,first));
    CHECK(pf_gs_record_play(&store,first,PF_GS_SUCCESS)==PF_GS_OK);
    pf_launcher_gaming_changed(&s);
    press(&s,"AB");
    CHECK(s.opened==8&&s.saved_index==0&&!s.gaming_dirty);
    press(&s,"A");
    s.rom_root_id="other";
    press(&s,"A");
    CHECK(s.opened==8&&!s.gaming_dirty);
    press(&s,"A");
    CHECK(s.opened==8);
    press(&s,"DA");
    CHECK(s.opened==6&&!strcmp(s.details_id,missing));
    press(&s,"BB");
    CHECK(s.opened==1&&s.platform_index==2);
}

static void test_history_order(void){
    pf_launcher s=start();
    const char *ids[]={first,second,"game:v1:main:1:ATARI/Comet Field (USA).a26"};
    for (unsigned i=0;i<3;i++){
        CHECK(pf_gs_record_play(&store,ids[i],PF_GS_SUCCESS)==PF_GS_OK);
    }
    press(&s,"AUA");
    for (unsigned i=0;i<3;i++){
        press(&s,"A");
        CHECK(s.opened==6&&!strcmp(s.details_id,ids[2u-i]));
        press(&s,"BD");
    }
}

static void test_list_events(void){
    for (int recent=0;recent<=1;recent++){
        for (unsigned event=0;event<PF_ACTION_COUNT;event++){
            pf_launcher s=start();
            for (unsigned i=0;i<10;i++){
                char id[64];
                snprintf(id,sizeof id,"game:v1:main:0:g%u",i);
                CHECK(pf_gs_set_favorite(&store,id,1)==PF_GS_OK);
                CHECK(pf_gs_record_play(&store,id,PF_GS_SUCCESS)==PF_GS_OK);
            }
            press(&s,recent?"AUA":"AUUA");
            CHECK(s.opened==7+recent&&scratch.count==10);
            pf_launcher_input(&s,(pf_action)event);
            int expected=event==PF_BACK?1:event==PF_SEARCH?5:7+recent;
            uint32_t row=event==PF_DOWN?1u:event==PF_RIGHT||event==PF_PAGE_NEXT?7u:0u;
            CHECK(s.opened==expected&&s.saved_index==row);
            if (event==PF_RIGHT||event==PF_PAGE_NEXT){
                press(&s,"WW");
                CHECK(s.saved_index==7);
                press(&s,"DDDD");
                CHECK(s.saved_index==9);
                press(&s,"Q");
                CHECK(s.saved_index==2);
            }
            pairs++;
        }
    }
}

static void test_page_edge_removal(void){
    for (int resolved=0;resolved<=1;resolved++){
        pf_launcher s=start();
        char id[64];
        for (unsigned i=0;i<PF_LAUNCHER_PAGE_ROWS;i++){
            snprintf(id,sizeof id,"game:v1:main:0:%u.zip",i);
            CHECK(pf_gs_set_favorite(&store,id,1)==PF_GS_OK);
            CHECK(pf_gs_record_play(&store,id,PF_GS_SUCCESS)==PF_GS_OK);
        }
        press(&s,"AUADW");
        CHECK(scratch.count==7&&s.saved_index==1);
        press(&s,"DQ");
        CHECK(s.opened==PF_SCREEN_RECENT&&s.saved_index==2);
        press(&s,"BUADW");
        CHECK(scratch.count==7&&s.saved_index==1);
        press(&s,"DQ");
        CHECK(s.opened==PF_SCREEN_FAVORITES&&s.saved_index==2);
        const char *last=resolved?second:missing;
        CHECK(pf_gs_set_favorite(&store,last,1)==PF_GS_OK);
        pf_launcher_gaming_changed(&s);
        press(&s,"W");
        CHECK(s.saved_index==7&&!strcmp(s.saved_focus_id,last));
        press(&s,"A");
        if (resolved){
            CHECK(s.opened==PF_SCREEN_DETAILS&&!strcmp(s.details_id,last));
            press(&s,"AB");
        }else{
            CHECK(s.confirm_remove);
            press(&s,"A");
        }
        CHECK(s.opened==PF_SCREEN_FAVORITES&&scratch.count==7&&s.gaming_dirty);
        CHECK(s.saved_index==6&&!strcmp(s.saved_focus_id,id));
        CHECK(!pf_gs_is_favorite(&store,last));
    }
}

static void test_empty_after_details(void){
    for (int moved=0;moved<=1;moved++){
        pf_launcher s=start();
        if (moved){
            CHECK(pf_gs_set_favorite(&store,first,1)==PF_GS_OK);
        }
        CHECK(pf_gs_set_favorite(&store,second,1)==PF_GS_OK);
        press(&s,moved?"AUUADA":"AUUAA");
        CHECK(s.opened==PF_SCREEN_DETAILS&&!strcmp(s.details_id,second));
        press(&s,"A");
        CHECK(s.gaming_dirty&&!pf_gs_is_favorite(&store,second));
        if (moved){
            CHECK(pf_gs_set_favorite(&store,first,0)==PF_GS_OK);
            pf_launcher_gaming_changed(&s);
        }
        press(&s,"B");
        CHECK(s.opened==PF_SCREEN_FAVORITES&&scratch.valid&&scratch.count==0);
        CHECK(s.saved_index==0&&s.saved_focus_id[0]==0);
        press(&s,"A");
        CHECK(s.opened==PF_SCREEN_FAVORITES&&!s.confirm_remove);
    }
}

static void test_search_return(void){
    for(int recent=0;recent<=1;recent++){
        pf_launcher s=start();
        press(&s,recent?"AUA":"AUUA");
        CHECK(!strcmp(pf_launcher_screen_name(pf_launcher_screen(&s)),
                      recent?"recent":"favorites"));
        press(&s,"YB");
        CHECK(pf_launcher_screen(&s)==PF_SCREEN_GLOBAL_RESULTS&&s.match_count==catalog.count);
        press(&s,"B");
        CHECK(s.opened==1&&s.platform_index==0);
    }
}

static void test_confirm_events(void){
    for (unsigned event=0;event<=PF_ACTION_COUNT;event++){
        pf_launcher s=start();
        CHECK(pf_gs_set_favorite(&store,missing,1)==PF_GS_OK);
        press(&s,"AUUAA");
        CHECK(s.confirm_remove&&s.opened==7);
        pf_launcher_input(&s,(pf_action)event);
        CHECK(s.opened==7&&s.saved_index==0);
        CHECK(s.confirm_remove==(event!=PF_ACCEPT&&event!=PF_BACK));
        CHECK(s.gaming_dirty==(event==PF_ACCEPT));
        CHECK(store.favorite_count==(event==PF_ACCEPT?0u:1u));
        if (event<PF_ACTION_COUNT){
            pairs++;
        }
    }
}

static void test_bounds(void){
    for (int recent=0;recent<=1;recent++){
        pf_launcher s=start();
        unsigned limit=recent?PF_GS_MAX_HISTORY:PF_GS_MAX_FAVORITES;
        store.next_seq=limit+1u;
        for (unsigned i=0;i<limit;i++){
            char id[64];
            snprintf(id,sizeof id,"game:v1:main:0:%04u.zip",i);
            if (recent){
                strcpy(store.history[i].game_id,id);
                store.history[i].play_count=1;
                store.history[i].last_seq=limit-i;
            }else{
                strcpy(store.favorites[i].game_id,id);
            }
        }
        size_t *count=recent?&store.history_count:&store.favorite_count;
        *count=limit;
        press(&s,recent?"AUA":"AUUA");
        CHECK(scratch.valid&&scratch.count==limit);
        s.saved_index=UINT32_MAX;
        press(&s,"D");
        CHECK(s.saved_index==limit-1u);
        CHECK(!strcmp(s.saved_focus_id,
                      recent?"game:v1:main:0:0099.zip":"game:v1:main:0:0999.zip"));
        *count=limit+1u;
        pf_launcher_gaming_changed(&s);
        press(&s,"A");
        CHECK(!scratch.valid&&s.saved_index==0&&!s.confirm_remove&&!s.gaming_dirty);
        *count=limit;
        for (unsigned i=0;i<2;i++){
            char *id=recent?store.history[i].game_id:store.favorites[i].game_id;
            static char original[PF_GS_MAX_GAME_ID+1u];
            strcpy(original,id);
            memset(id,'z',sizeof original);
            pf_launcher_gaming_changed(&s);
            press(&s,"A");
            CHECK(!scratch.valid&&!s.confirm_remove&&!s.gaming_dirty);
            strcpy(id,original);
        }
        pf_launcher_gaming_changed(&s);
        CHECK(scratch.valid&&scratch.count==limit);
    }
    pf_launcher s=start();
    char *id=store.favorites[0].game_id;
    const char prefix[]="game:v1:abcdefghijklmnopqrstuvwxyz012345:10:";
    memcpy(id,prefix,sizeof prefix-1u);
    memset(id+sizeof prefix-1u,'x',PF_CATALOG_MAX_STRING);
    id[PF_GS_MAX_GAME_ID]=0;
    store.favorite_count=1;
    press(&s,"AUUA");
    CHECK(scratch.valid&&strlen(s.saved_focus_id)==PF_GS_MAX_GAME_ID);
    press(&s,"AA");
    CHECK(s.gaming_dirty&&scratch.count==0);
}

static void test_platform_replacement(int catalog_gap){
    for (int attach=0;attach<=1;attach++){
        pf_launcher s=start();
        if (attach){
            s.gaming=NULL;
            s.saved_list=NULL;
        }
        press(&s,"AD");
        CHECK(s.platform==PF_SYSTEM_ATARI);
        if (catalog_gap){
            s.catalog=NULL;
            s.indexed=0;
        }
        s.gaming=attach?&store:NULL;
        s.saved_list=attach?&scratch:NULL;
        pf_launcher_gaming_changed(&s);
        if (catalog_gap){
            press(&s,"A");
            CHECK(pf_launcher_screen(&s)==PF_SCREEN_MODE);
            s.catalog=&catalog;
        }
        press(&s,"A");
        CHECK(pf_launcher_screen(&s)==PF_SCREEN_GAMES&&s.platform==PF_SYSTEM_ATARI);
    }
}

static void test_platform_tool_replacement(void){
    const char *keys[]={"AUUU","AUU","AU"};
    const pf_screen screens[]={PF_SCREEN_SEARCH,PF_SCREEN_FAVORITES,PF_SCREEN_RECENT};
    for (unsigned tool=0;tool<3;tool++){
        pf_launcher s=start();
        press(&s,keys[tool]);
        s.saved_list=&fresh;
        pf_launcher_gaming_changed(&s);
        CHECK(s.platform_index==tool);
        press(&s,"A");
        CHECK(pf_launcher_screen(&s)==screens[tool]);
        press(&s,tool?"B":"BB");
        s.saved_list=NULL;
        pf_launcher_gaming_changed(&s);
        CHECK(s.platform_index==(tool?1u:0u));
        press(&s,"A");
        CHECK(pf_launcher_screen(&s)==(tool?PF_SCREEN_GAMES:PF_SCREEN_SEARCH));
        CHECK(s.platform==PF_SYSTEM_ARCADE);
    }
}

static void test_favorite_replacement(void){
    memset(&fresh,0,sizeof fresh);
    pf_launcher s=start();
    CHECK(pf_gs_set_favorite(&store,first,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&store,second,1)==PF_GS_OK);
    press(&s,"AUUAD");
    CHECK(s.saved_index==1&&!strcmp(s.saved_focus_id,second));
    pf_gs_init(&replacement);
    CHECK(pf_gs_set_favorite(&replacement,second,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&replacement,comet,1)==PF_GS_OK);
    s.gaming=&replacement;
    s.saved_list=&fresh;
    pf_launcher_gaming_changed(&s);
    CHECK(s.saved_index==0);
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_DETAILS&&!strcmp(s.details_id,second));
}

static void test_recent_replacement(void){
    pf_launcher s=start();
    CHECK(pf_gs_record_play(&store,second,PF_GS_SUCCESS)==PF_GS_OK);
    CHECK(pf_gs_record_play(&store,first,PF_GS_SUCCESS)==PF_GS_OK);
    press(&s,"AUAD");
    CHECK(s.opened==PF_SCREEN_RECENT&&s.saved_index==1&&!strcmp(s.saved_focus_id,second));
    pf_gs_init(&replacement);
    CHECK(pf_gs_record_play(&replacement,comet,PF_GS_SUCCESS)==PF_GS_OK);
    CHECK(pf_gs_record_play(&replacement,second,PF_GS_SUCCESS)==PF_GS_OK);
    memset(&fresh,0,sizeof fresh);
    s.gaming=&replacement;
    s.saved_list=&fresh;
    pf_launcher_gaming_changed(&s);
    CHECK(s.saved_index==0&&!strcmp(s.saved_focus_id,second));
    press(&s,"A");
    CHECK(pf_launcher_screen(&s)==PF_SCREEN_DETAILS&&!strcmp(s.details_id,second));
}

static void test_refresh_guards(void){
    pf_launcher s=start();
    CHECK(pf_gs_set_favorite(&store,first,1)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&store,missing,1)==PF_GS_OK);
    press(&s,"AUUA");
    /* Cached record no longer matches the current root. */
    s.rom_root_id="away";
    press(&s,"A");
    CHECK(s.opened==7&&!s.confirm_remove&&!s.gaming_dirty);
    s.rom_root_id="main";
    press(&s,"DA");
    CHECK(s.confirm_remove);
    /* The confirmed game reappears before the second press. */
    s.rom_root_id="other";
    press(&s,"A");
    CHECK(!s.confirm_remove&&scratch.count==2&&!s.gaming_dirty);
    press(&s,"A");
    CHECK(s.opened==6&&!strcmp(s.details_id,missing));
    s.gaming=NULL;
    pf_launcher_gaming_changed(&s);
    press(&s,"B");
    CHECK(s.opened==1&&s.platform_index==s.platform+1u);
    s=start();
    CHECK(pf_gs_set_favorite(&store,missing,1)==PF_GS_OK);
    press(&s,"AUUAA");
    CHECK(s.confirm_remove);
    /* Same row now holds a different missing ID: confirmation cannot remove it. */
    CHECK(pf_gs_set_favorite(&store,missing,0)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(&store,"game:v1:new:0:gone",1)==PF_GS_OK);
    press(&s,"A");
    CHECK(!s.confirm_remove&&!s.gaming_dirty&&store.favorite_count==1u);
    press(&s,"A");
    CHECK(s.confirm_remove);
    s.indexed=0;
    press(&s,"A");
    CHECK(!s.confirm_remove&&!s.gaming_dirty);
    /* Lose search scratch while a list is open: keep the current row. */
    s.matches=NULL;
    press(&s,"Y");
    CHECK(s.opened==7&&s.saved_index==0);
    /* A catalog read failure prevents deleting an entry as missing. */
    pf_catalog unreadable=catalog;
    unreadable.file=NULL;
    s.catalog=&unreadable;
    s.indexed=0;
    press(&s,"A");
    CHECK(!scratch.valid&&!s.confirm_remove);
    s.catalog=&catalog;
    s.indexed=0;
    press(&s,"D");
    CHECK(scratch.valid&&!strcmp(s.saved_focus_id,"game:v1:new:0:gone"));
    s.gaming=NULL;
    pf_launcher_gaming_changed(&s);
    CHECK(s.opened==1);
}

int main(int argc,char **argv){
    static char path[1024];
    if (argc!=2){
        return 2;
    }
    snprintf(path,sizeof path,"%s/catalog/golden.pfc",argv[1]);
    if (!pf_catalog_open(&catalog,path)){
        return 2;
    }
    test_favorites();
    test_recent();
    test_history_order();
    test_list_events();
    test_page_edge_removal();
    test_empty_after_details();
    test_search_return();
    test_confirm_events();
    test_bounds();
    test_platform_replacement(0);
    test_platform_replacement(1);
    test_platform_tool_replacement();
    test_favorite_replacement();
    test_recent_replacement();
    test_refresh_guards();
    pf_catalog_close(&catalog);
    printf("saved-lists: %d failures, %u/27 list state/event pairs\n",failures,pairs);
    return failures?1:0;
}
