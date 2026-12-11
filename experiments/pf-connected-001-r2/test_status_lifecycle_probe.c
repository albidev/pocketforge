#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#ifndef PF_STOCK_LINKED_PROBE
#include <dlfcn.h>
#endif

static unsigned frames,fresh;
static void video(const void *p,unsigned w,unsigned h,size_t pitch){
    assert(p&&w==1&&h==1&&pitch==2);
    unsigned value=*(const uint16_t *)p;
    assert(value<=1);frames++;fresh=value;
}
static void pause_ms(void){
    const struct timespec delay={0,1000000};
    nanosleep(&delay,0);
}
#ifdef PF_STOCK_LINKED_PROBE
void retro_init(void);
void retro_deinit(void);
void retro_set_video_refresh(retro_video_refresh_t);
bool retro_load_game(const struct retro_game_info *);
void retro_unload_game(void);
void retro_reset(void);
void retro_run(void);
#endif
int main(int argc,char **argv){
#ifdef PF_STOCK_LINKED_PROBE
    (void)argv;assert(argc==1);
#else
    assert(argc==2);
#endif
    for(unsigned cycle=0;cycle<16;cycle++){
#ifndef PF_STOCK_LINKED_PROBE
        void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
        if(!h){puts(dlerror());return 1;}
#define GET(ret,name,args) ret (*name) args=(ret (*) args)dlsym(h,#name);assert(name)
        GET(void,retro_init,(void));
        GET(void,retro_deinit,(void));
        GET(void,retro_set_video_refresh,(retro_video_refresh_t));
        GET(bool,retro_load_game,(const struct retro_game_info *));
        GET(void,retro_unload_game,(void));
        GET(void,retro_reset,(void));
        GET(void,retro_run,(void));
#undef GET
#endif
        const struct retro_game_info g={"synthetic",0,0,0};
        unsigned before=frames;
        retro_init();retro_set_video_refresh(video);
        retro_run();assert(frames==before);
        assert(!retro_load_game(0));
        assert(retro_load_game(&g));
        retro_run();assert(frames==before+1&&!fresh);
        for(unsigned i=0;i<1000&&!fresh;i++){retro_run();pause_ms();}
        assert(fresh);
        retro_reset();retro_run();assert(!fresh);
        /* Submit synthetic work then reset before the owner can consume it. */
        for(unsigned i=0;i<50;i++)retro_run();
        retro_reset();retro_run();assert(!fresh);
        retro_unload_game();retro_unload_game();
        before=frames;retro_run();assert(frames==before);
        assert(retro_load_game(&g));retro_run();assert(!fresh);
        for(unsigned i=0;i<50;i++)retro_run();
        retro_deinit();retro_deinit();
        before=frames;retro_run();assert(frames==before);
#ifndef PF_STOCK_LINKED_PROBE
        assert(!dlclose(h));
#endif
    }
#ifdef PF_STOCK_LINKED_PROBE
    puts("PASS shared worker stock-linked lifecycle: 16/16 load, reset, unload, deinit cycles");
#else
    puts("PASS shared worker dynamic lifecycle: 16/16 dlopen, load, reset, unload, deinit, dlclose cycles");
#endif
    return 0;
}
