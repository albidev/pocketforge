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
static pf_launcher_saved_list scratch;
static uint32_t matches[20];
static pf_catalog catalog;
static const char first[]="game:v1:main:0:MAME/pixelrun.zip";
static const char second[]="game:v1:main:0:roms/MAME/pixelrun.zip";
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
    CHECK(s.opened==7&&s.saved_index==1&&!strcmp(scratch.focus_id,missing));
    CHECK(scratch.count==2&&!pf_gs_is_favorite(&store,second));
    press(&s,"A");
    CHECK(s.opened==7&&s.confirm_remove&&pf_gs_is_favorite(&store,missing));
    press(&s,"B");
    CHECK(s.opened==7&&!s.confirm_remove&&scratch.count==2);
    press(&s,"A");
    CHECK(pf_gs_set_favorite(&store,second,1)==PF_GS_OK);
    pf_launcher_gaming_changed(&s);
    CHECK(!s.confirm_remove&&s.saved_index==2&&!strcmp(scratch.focus_id,missing));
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
    CHECK(s.opened==8&&scratch.count==2&&!strcmp(scratch.focus_id,missing));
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

int main(int argc,char **argv){
    char path[1024];
    if (argc!=2){
        return 2;
    }
    snprintf(path,sizeof path,"%s/catalog/golden.pfc",argv[1]);
    if (!pf_catalog_open(&catalog,path)){
        return 2;
    }
    test_favorites();
    test_recent();
    test_list_events();
    pf_catalog_close(&catalog);
    printf("saved-lists: %d failures, %u/18 list state/event pairs\n",failures,pairs);
    return failures?1:0;
}
