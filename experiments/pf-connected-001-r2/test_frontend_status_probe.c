#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
static unsigned keys,frames;
static uint16_t frame[640*480];
static uint32_t expected[640*480];
static pf_surface surface={expected,640,480,640};
static bool rgb=true;
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565&&rgb;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){
    assert(p&&w==640&&h==480&&pitch==1280);memcpy(frame,p,sizeof frame);frames++;
}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){
    assert(p==0&&d==1&&i==0&&k<16);return (keys>>k)&1u;
}
static int matches(const char *state){
    pf_clear(&surface,PF_COLOR_BG);
    pf_text_draw(&surface,24,210,state,3,PF_COLOR_CONNECTED);
    for(unsigned y=210;y<231;y++)for(unsigned x=24;x<616;x++){
        uint32_t c=expected[y*640+x];
        unsigned r=(c>>19)&31u,g=(c>>10)&63u,b=(c>>3)&31u;
        uint16_t p=(uint16_t)(rgb?((r<<11)|(g<<5)|b):((r<<10)|((g>>1)<<5)|b));
        if(frame[y*640+x]!=p)return 0;
    }
    return 1;
}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);
    for(unsigned cycle=0;cycle<8;cycle++){
        rgb=(cycle%2)==0;
        void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
        GET(void,retro_init,(void));GET(void,retro_deinit,(void));
        GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
        GET(void,retro_set_input_state,(retro_input_state_t));GET(bool,retro_load_game,(const struct retro_game_info*));
        GET(void,retro_run,(void));GET(void,retro_reset,(void));GET(void,retro_unload_game,(void));
        retro_set_environment(env);retro_set_video_refresh(video);retro_set_input_state(input);
        retro_init();assert(!retro_load_game(0));
        struct retro_game_info g={"synthetic.nes",0,0,0};
        assert(retro_load_game(&g));keys=0;retro_run();assert(matches("IDLE"));
        for(unsigned j=0;j<3;j++){
            keys=1u<<8;retro_run();keys=0;
            for(unsigned i=0;i<2000&&!matches("STATUS PASS");i++){
                retro_run();const struct timespec delay={0,1000000};nanosleep(&delay,0);
            }
            assert(matches("STATUS PASS"));retro_run();
        }
        keys=1;retro_run();assert(matches("IDLE"));keys=0;retro_run();
        /* Cancel an in-flight read without accepting its result. */
        keys=1u<<8;retro_run();keys=0;retro_run();
        keys=1;retro_run();keys=0;
        for(unsigned i=0;i<2000&&!matches("IDLE");i++){
            retro_run();const struct timespec delay={0,1000000};nanosleep(&delay,0);
        }
        assert(matches("IDLE"));
        keys=1u<<8;retro_run();retro_reset();keys=0;retro_run();assert(matches("IDLE"));
        keys=1u<<8;retro_run();retro_unload_game();retro_unload_game();
        unsigned before=frames;retro_run();assert(frames==before);
        keys=0;assert(retro_load_game(&g));retro_run();assert(matches("IDLE"));
        keys=1u<<8;retro_run();retro_deinit();retro_deinit();before=frames;retro_run();assert(frames==before);
        assert(!dlclose(h));
    }
    puts("PASS frontend manual status diagnostic (stub USB): 8/8 lifecycle cycles, A read, B cancel, reset, RGB565 and RGB1555");
    return 0;
}
