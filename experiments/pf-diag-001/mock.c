#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <dlfcn.h>
#include <string.h>
static unsigned mask, frames, polls, shutdowns, reads, audio_frames;
static bool accept_format=true, accept_shutdown;
static uint16_t screen[640*480];
static bool env(unsigned cmd,void *p){
    if(cmd==10){assert(*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565);return accept_format;}
    if(cmd==7){assert(!p);shutdowns++;return accept_shutdown;}
    return false;
}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){
    assert(p&&w==640&&h==480&&pitch==1280);memcpy(screen,p,sizeof screen);frames++;
}
static void poll(void){polls++;}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned id){
    assert(p==0&&d==1&&i==0&&id<16);reads++;return (mask>>id)&1u;
}
static size_t audio(const int16_t *p,size_t n){assert(n==800);for(size_t i=0;i<2*n;i++)assert(!p[i]);audio_frames+=n;return n;}
static uint16_t cell(unsigned id){return screen[(150+(id/4)*51)*640+24+(id%4)*150];}
static unsigned status_hash(void){
    unsigned h=0;
    for(unsigned y=373;y<387;y++)for(unsigned x=155;x<430;x++)h=h*31u+screen[y*640+x];
    return h;
}
static unsigned count_hash(unsigned id){
    unsigned x=24+(id%4)*150+6,y=150+(id/4)*51+24,h=0;
    for(unsigned j=0;j<14;j++)for(unsigned i=0;i<60;i++)h=h*31u+screen[(y+j)*640+x+i];
    return h;
}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(unsigned,retro_api_version,(void)); GET(void,retro_init,(void)); GET(void,retro_deinit,(void));
    GET(void,retro_set_environment,(retro_environment_t)); GET(void,retro_set_video_refresh,(retro_video_refresh_t));
    GET(void,retro_set_input_poll,(retro_input_poll_t)); GET(void,retro_set_input_state,(retro_input_state_t));
    GET(void,retro_set_audio_sample_batch,(retro_audio_sample_batch_t)); GET(void,retro_get_system_info,(struct retro_system_info*));
    GET(void,retro_get_system_av_info,(struct retro_system_av_info*)); GET(bool,retro_load_game,(const struct retro_game_info*));
    GET(void,retro_run,(void)); GET(void,retro_unload_game,(void)); GET(void,retro_reset,(void));
    assert(retro_api_version()==1);struct retro_system_info info;retro_get_system_info(&info);assert(!strcmp(info.valid_extensions,"nes")&&info.need_fullpath);
    struct retro_system_av_info av;retro_get_system_av_info(&av);assert(av.geometry.base_width==640&&av.geometry.base_height==480&&av.timing.fps==60&&av.timing.sample_rate==48000);
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_poll(poll);retro_set_input_state(input);retro_set_audio_sample_batch(audio);
    retro_run();assert(!frames);assert(!retro_load_game(NULL));struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    assert(retro_load_game(&g));retro_run();uint16_t idle=cell(0);unsigned zero=count_hash(0), initial_status=status_hash(), one=0, two=0;
    for(unsigned id=0;id<16;id++){
        mask=1u<<id;retro_run();assert(cell(id)!=idle);for(unsigned j=0;j<16;j++)if(j!=id)assert(cell(j)==idle);
        retro_run();mask=0;retro_run();unsigned once=count_hash(id);assert(once!=zero);assert(cell(id)==idle);if(id==0)one=once;else assert(once==one);
        mask=1u<<id;retro_run();mask=0;retro_run();assert(count_hash(id)!=once);if(id==0)two=count_hash(id);else assert(count_hash(id)==two);
    }
    assert(!shutdowns);puts("[PASS] 16 input IDs, live cells, edge counters, B independent");
    const unsigned combo=(1u<<1)|(1u<<9);mask=combo;retro_run();retro_run();assert(shutdowns==1);unsigned rejected=status_hash();assert(rejected!=initial_status);
    mask=0;retro_run();mask=combo;retro_run();assert(shutdowns==2);mask=0;retro_run();accept_shutdown=true;mask=combo;retro_run();assert(shutdowns==3);assert(status_hash()!=rejected&&status_hash()!=initial_status);
    mask=0;retro_run();mask=combo;retro_run();assert(shutdowns==3);puts("[PASS] shutdown rejection, retry, acceptance latch");
    mask=0;retro_reset();retro_run();assert(count_hash(0)==zero&&status_hash()==initial_status);accept_shutdown=false;mask=combo;retro_run();assert(shutdowns==4);
    retro_unload_game();unsigned saved=frames;retro_run();assert(frames==saved);
    mask=0;accept_format=false;assert(retro_load_game(&g));retro_run();assert((cell(0)&0x8000u)==0);retro_unload_game();retro_deinit();
    retro_set_environment(NULL);retro_init();assert(retro_load_game(&g));mask=combo;retro_run();assert(shutdowns==4);retro_unload_game();retro_deinit();
    assert(polls==frames&&reads==frames*16&&audio_frames==frames*800);dlclose(h);puts("[PASS] reset, unload, relaunch, fallback pixel format, missing environment, silent audio");
    puts("PF-DIAG-001 lifecycle PASS");return 0;
}
