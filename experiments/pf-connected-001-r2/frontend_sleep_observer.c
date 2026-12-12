/* Separate observation-only diagnostic. No USB, polling, writes or power calls. */
#include "retro.h"
#include "sleep_observer.h"
#include "pf_text.h"
#include "pf_theme.h"
#ifdef PF_DIAG_TEST
#include <stdlib.h>
#endif
#define API __attribute__((visibility("default")))
#define W 640u
#define H 480u
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t audio_sample;
static uint32_t pixels[W*H];
static uint16_t frame[W*H];
static int16_t silence[1600];
static pf_surface surface={pixels,W,H,W};
static pf_sleep_observer observer;
static enum retro_pixel_format format;
static bool loaded,dirty,sleep_seen,wake_seen;
static pf_sleep_flag last;
static void reset_observation(void){
    last=PF_SLEEP_UNKNOWN;sleep_seen=false;wake_seen=false;dirty=true;
}
static void close_session(void){
    loaded=false;(void)pf_sleep_observer_detach(&observer);reset_observation();
}
static void draw(void){
    pf_clear(&surface,PF_COLOR_BG);
    pf_text_draw(&surface,24,24,"POCKETFORGE",3,PF_COLOR_GAMING);
    pf_text_draw(&surface,24,82,"LIFECYCLE OBSERVER",3,PF_COLOR_CONNECTED);
    pf_text_draw(&surface,24,125,"READ ONLY / NO USB POLLING",2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,180,"SHARED SLEEP FLAG",2,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,210,last==PF_SLEEP_FLAG_SET?"FLAG SET":last==PF_SLEEP_FLAG_CLEAR?"FLAG CLEAR":"IPC UNKNOWN",3,PF_COLOR_CONNECTED);
    pf_text_draw(&surface,24,268,sleep_seen?"SLEEP SEEN: YES":"SLEEP SEEN: NO",2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,300,wake_seen?"WAKE SEEN: YES":"WAKE SEEN: NO",2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,355,"SAMPLES ONLY WHILE FRONTEND RUNS",2,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,385,"CLEAR DOES NOT PROVE AWAKE",2,PF_COLOR_MUTED);
    pf_rect(&surface,24,430,592,1,PF_COLOR_BORDER);
    pf_text_draw(&surface,24,445,"SELECT + START: STOCK MENU",2,PF_COLOR_TEXT);
    for(size_t i=0;i<W*H;i++){
        uint32_t c=pixels[i];unsigned r=(c>>19)&31u,g=(c>>10)&63u,b=(c>>3)&31u;
        frame[i]=(uint16_t)(format==RETRO_PIXEL_FORMAT_RGB565?
                             (r<<11)|(g<<5)|b:(r<<10)|((g>>1)<<5)|b);
    }
    dirty=false;
}
API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){(void)cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){audio_sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_init(void){close_session();}
API void retro_deinit(void){close_session();}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge Lifecycle Observer","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();
    if(!g||!video||observer.word)return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env||!env(10,&format))format=RETRO_PIXEL_FORMAT_0RGB1555;
#ifdef PF_DIAG_TEST
    const char *path=getenv("PF_SLEEP_TEST_PATH");
#else
    const char *path="/tmp/cubegame_status";
#endif
    (void)pf_sleep_observer_attach(&observer,path);
    loaded=true;dirty=true;return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){reset_observation();}
API void retro_run(void){
    if(!loaded||!video)return;
    if(poll)poll();
    pf_sleep_flag flag=pf_sleep_observer_sample(&observer);
    if(flag==PF_SLEEP_FLAG_SET&&!sleep_seen){sleep_seen=true;dirty=true;}
    if(last==PF_SLEEP_FLAG_SET&&flag==PF_SLEEP_FLAG_CLEAR&&!wake_seen){wake_seen=true;dirty=true;}
    if(flag!=last){last=flag;dirty=true;}
    if(dirty)draw();
    video(frame,W,H,W*sizeof(uint16_t));
    if(audio)(void)audio(silence,800);
    else if(audio_sample)for(unsigned i=0;i<800;i++)audio_sample(0,0);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
