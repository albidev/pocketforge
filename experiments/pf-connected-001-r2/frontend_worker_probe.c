/* Full Libretro ABI diagnostic, separate from the normal core.
 * Manual synthetic worker only: no USB/network, no polling or persistence. */
#include "retro.h"
#include "controls.h"
#include "input_ipc.h"
#include "status_worker.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <stdio.h>
#define API __attribute__((visibility("default")))
#define W 640u
#define H 480u
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_input_state_t input;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t audio_sample;
static uint32_t pixels[W*H];
static uint16_t frame[W*H];
static int16_t silence[1600];
static pf_surface surface={pixels,W,H,W};
static pf_status_worker worker;
static struct pf_input_ipc ipc;
static struct pf_nav nav;
static enum retro_pixel_format format;
static bool loaded,attached,dirty,pending;
static unsigned completed;
static uint64_t ticket;
static const char *state="IDLE";

static int synthetic(void *context,pf_poll_view view,pf_status_sample *out){
    (void)context;
    if(view!=PF_POLL_WIFI)return 0;
    *out=(pf_status_sample){.net={PF_CONN_DOWN,PF_CONN_DOWN,PF_CONN_DOWN}};
    return 1;
}
static void stop_worker(void){
    pf_status_worker_destroy(&worker);
    pending=false;state="IDLE";dirty=true;
}
static void close_session(void){
    loaded=false;stop_worker();attached=false;
    (void)pf_input_detach(&ipc);
    nav=(struct pf_nav){0};completed=0;ticket=0;
}
static void draw(void){
    char count[40];
    snprintf(count,sizeof count,"COMPLETED: %u",completed);
    pf_clear(&surface,PF_COLOR_BG);
    pf_text_draw(&surface,24,24,"POCKETFORGE",3,PF_COLOR_GAMING);
    pf_text_draw(&surface,24,82,"WORKER DIAGNOSTIC",3,PF_COLOR_CONNECTED);
    pf_text_draw(&surface,24,125,"SYNTHETIC ONLY - NO USB OR NETWORK",2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,180,"STATE",2,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,210,state,3,PF_COLOR_CONNECTED);
    pf_text_draw(&surface,24,268,count,2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,305,attached?"NATIVE INPUT":"FRONTEND INPUT",2,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,365,"SELECT + START: STOCK MENU",2,PF_COLOR_MUTED);
    pf_rect(&surface,24,430,592,1,PF_COLOR_BORDER);
    pf_text_draw(&surface,24,445,"A TEST     B STOP",2,PF_COLOR_TEXT);
    for(size_t i=0;i<W*H;i++){
        uint32_t c=pixels[i];
        unsigned r=(c>>19)&31u,g=(c>>10)&63u,b=(c>>3)&31u;
        frame[i]=(uint16_t)(format==RETRO_PIXEL_FORMAT_RGB565?
                             (r<<11)|(g<<5)|b:(r<<10)|((g>>1)<<5)|b);
    }
    dirty=false;
}
API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){input=cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){audio_sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_init(void){close_session();}
API void retro_deinit(void){close_session();}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge Worker Diagnostic","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();
    if(!g||!video||ipc.words)return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env||!env(10,&format))format=RETRO_PIXEL_FORMAT_0RGB1555;
#ifndef PF_DIAG_TEST
    attached=pf_input_attach(&ipc,"/tmp/joy_key");
#endif
    loaded=true;dirty=true;return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){stop_worker();nav=(struct pf_nav){0};completed=0;ticket=0;}
API void retro_run(void){
    if(!loaded||!video)return;
    if(poll)poll();
    struct pf_input_sample s={0};
    if(attached&&!pf_input_sample(&ipc,&s)){attached=false;(void)pf_input_detach(&ipc);dirty=true;}
    unsigned lr=0;
    if(!attached&&input)for(unsigned i=0;i<16;i++)if(input(0,1,0,i))lr|=1u<<i;
    int a=pf_nav_step(&nav,attached,s.word0,lr);
    if(a==5)stop_worker();
    else if(a==4&&!pending){
        if(!worker.initialized&&!pf_status_worker_init(&worker,synthetic,0))state="INIT FAILED";
        else if(ticket==UINT64_MAX||!pf_status_worker_submit(&worker,PF_POLL_WIFI,++ticket))state="SUBMIT FAILED";
        else {pending=true;state="TEST RUNNING";}
        dirty=true;
    }
    pf_status_work_result result;
    if(pending&&pf_status_worker_take(&worker,&result)){
        pending=false;
        if(result.ticket==ticket&&result.view==PF_POLL_WIFI&&result.outcome==PF_STATUS_WORK_OK){
            if(completed<9999)completed++;
            state="SYNTHETIC PASS";
        }else state="TEST FAILED";
        dirty=true;
    }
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
