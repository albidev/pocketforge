/* Combined diagnostic only: read-only sleep sampling, explicit metadata and manual status. */
#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "controls.h"
#include "input_ipc.h"
#include "status_worker.h"
#include "status_source.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <stdio.h>
#include <time.h>
#include "lifecycle_trace.h"
#include "usb_discovery.h"
#ifdef PF_DIAG_TEST
#include <stdlib.h>
#endif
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
static bool loaded,attached,dirty,pending,cancelled;
static unsigned completed;
static uint64_t ticket;
static const char *state="IDLE";
static pf_sleep_observer observer;
static pf_lifecycle_trace trace;
static pthread_t trace_thread;
static pthread_mutex_t trace_lock;
static bool tracing,trace_stop;
static uint64_t read_start,read_max,join_max;
static unsigned time_error;
static const char *presence="NOT CHECKED";
static const char *drain="NOT TESTED";

static void *trace_run(void *unused){
    (void)unused;
    const struct timespec delay={0,100000000};
    for(;;){
        pthread_mutex_lock(&trace_lock);
        if(trace_stop){pthread_mutex_unlock(&trace_lock);break;}
        pf_trace_sample(&trace,pf_trace_now(),pf_sleep_observer_sample(&observer));
        pthread_mutex_unlock(&trace_lock);
        (void)nanosleep(&delay,0);
    }
    return 0;
}
static void trace_begin(void){
    trace=(pf_lifecycle_trace){0};trace_stop=false;
#ifdef PF_DIAG_TEST
    const char *path=getenv("PF_SLEEP_TEST_PATH");
#else
    const char *path="/tmp/cubegame_status";
#endif
    (void)pf_sleep_observer_attach(&observer,path);
    if(pthread_mutex_init(&trace_lock,0))return;
    if(pthread_create(&trace_thread,0,trace_run,0)){pthread_mutex_destroy(&trace_lock);return;}
    tracing=true;
}
static void trace_end(void){
    if(tracing){
        pthread_mutex_lock(&trace_lock);trace_stop=true;pthread_mutex_unlock(&trace_lock);
        pthread_join(trace_thread,0);pthread_mutex_destroy(&trace_lock);tracing=false;
    }
    (void)pf_sleep_observer_detach(&observer);
}
static pf_lifecycle_trace snapshot(void){
    pf_lifecycle_trace t={0};
    if(tracing){pthread_mutex_lock(&trace_lock);t=trace;pthread_mutex_unlock(&trace_lock);}
    return t;
}
#ifdef PF_DIAG_TEST
API pf_lifecycle_trace pf_test_trace_snapshot(void){return snapshot();}
#endif
static void observe_duration(uint64_t start,uint64_t *max){
    uint64_t now=pf_trace_now();
    if(!start||!now||now<start){time_error=1;return;}
    if(now-start>*max)*max=now-start;
}
static void stop_worker(void){
    if(worker.initialized){
        uint64_t before=pf_trace_now();
        pf_status_worker_destroy(&worker);
        observe_duration(before,&join_max);
    }
    pending=false;cancelled=false;state="IDLE";dirty=true;
}
static void close_session(void){
    loaded=false;trace_end();stop_worker();attached=false;
    (void)pf_input_detach(&ipc);
    nav=(struct pf_nav){0};completed=0;ticket=0;
    read_start=read_max=join_max=0;time_error=0;
    presence="NOT CHECKED";drain="NOT TESTED";
}
static void check_presence(void){
    /* Metadata only. A matching USB candidate is not unique chip identity. */
#ifdef PF_DIAG_TEST
    pf_usb_snapshot s={.inventory=PF_USB_UNAVAILABLE,.candidate=PF_USB_UNKNOWN};
#else
    pf_usb_snapshot s=pf_usb_discover("/sys/bus/usb/devices","/dev","/sys/bus/usb/drivers","/sys/module");
#endif
    presence=s.inventory==PF_USB_PRESENT&&s.candidate==PF_USB_ABSENT?"ABSENT":
        s.inventory==PF_USB_PRESENT&&s.candidate==PF_USB_PRESENT&&s.usbfs_descriptor==PF_USB_PRESENT&&
        s.usbfs_address==PF_USB_PRESENT&&s.usbfs_path==PF_USB_PRESENT?"CANDIDATE PRESENT":"UNKNOWN";
}
static unsigned display_ms(uint64_t ms){return ms>999999u?999999u:(unsigned)ms;}
static void draw(void){
    pf_lifecycle_trace t=snapshot();
    char line[80];
    pf_clear(&surface,PF_COLOR_BG);
    pf_text_draw(&surface,24,24,"POCKETFORGE",3,PF_COLOR_GAMING);
    pf_text_draw(&surface,24,82,"LIFECYCLE LAB",3,PF_COLOR_CONNECTED);
    snprintf(line,sizeof line,"IPC %s / THREAD %s",t.last==PF_SLEEP_FLAG_SET?"SET":t.last==PF_SLEEP_FLAG_CLEAR?"CLEAR":"UNKNOWN",tracing?"ON":"OFF");
    pf_text_draw(&surface,24,124,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"SLEEP %s / WAKE %s",t.sleep_seen?"YES":"NO",t.wake_seen?"YES":"NO");
    pf_text_draw(&surface,24,150,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"FRAME %u / THREAD %u MS",display_ms(t.owner.max_gap_ms),display_ms(t.worker.max_gap_ms));
    pf_text_draw(&surface,24,176,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"TICKS WITHOUT FRAME: %u",t.max_samples_without_owner>999999u?999999u:t.max_samples_without_owner);
    pf_text_draw(&surface,24,202,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"USB: %s",presence);
    pf_text_draw(&surface,24,242,line,2,PF_COLOR_CONNECTED);
    snprintf(line,sizeof line,"%s / PASS COUNT %u",state,completed);
    pf_text_draw(&surface,24,268,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"READ %u / JOIN %u MS MAX",display_ms(read_max),display_ms(join_max));
    pf_text_draw(&surface,24,294,line,2,PF_COLOR_TEXT);
    snprintf(line,sizeof line,"CANCEL: %s",drain);
    pf_text_draw(&surface,24,320,line,2,PF_COLOR_TEXT);
    pf_text_draw(&surface,24,350,time_error||t.owner.clock_error||t.worker.clock_error?"WALL CLOCK ERROR / TIMING INVALID":"WALL CLOCK OBSERVATION ONLY",1,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,375,pending?"WAIT UNTIL READ OR CANCEL FINISHES":"POWER TEST ONLY WHILE IDLE",2,PF_COLOR_MUTED);
    pf_text_draw(&surface,24,400,"SELECT + START: STOCK MENU",1,PF_COLOR_MUTED);
    pf_rect(&surface,24,430,592,1,PF_COLOR_BORDER);
    pf_text_draw(&surface,24,445,attached?"A READ   B CANCEL   Y USB":"A READ   B CANCEL   NATIVE Y N/A",2,PF_COLOR_TEXT);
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
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge Lifecycle Lab","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();
    if(!g||!video||ipc.words||observer.word)return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env||!env(10,&format))format=RETRO_PIXEL_FORMAT_0RGB1555;
#ifndef PF_DIAG_TEST
    attached=pf_input_attach(&ipc,"/tmp/joy_key");
#endif
    trace_begin();loaded=true;dirty=true;return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){stop_worker();nav=(struct pf_nav){0};completed=0;ticket=0;}
API void retro_run(void){
    if(!loaded||!video)return;
    if(tracing){pthread_mutex_lock(&trace_lock);pf_trace_owner(&trace,pf_trace_now());pthread_mutex_unlock(&trace_lock);}
    if(poll)poll();
    struct pf_input_sample s={0};
    if(attached&&!pf_input_sample(&ipc,&s)){attached=false;(void)pf_input_detach(&ipc);dirty=true;}
    unsigned lr=0;
    if(!attached&&input)for(unsigned i=0;i<16;i++)if(input(0,1,0,i))lr|=1u<<i;
    int a=pf_nav_step(&nav,attached,s.word0,lr);
    if(a==5){
        if(pending){pf_status_worker_cancel(&worker);cancelled=true;state="DRAINING";dirty=true;}
        else stop_worker();
    }
    else if(a==4&&!pending){
        if(!worker.initialized&&!pf_status_worker_init(&worker,pf_status_local_source,0))state="INIT FAILED";
        else if(ticket==UINT64_MAX||!pf_status_worker_submit(&worker,PF_POLL_WIFI,++ticket))state="SUBMIT FAILED";
        else {pending=true;state="READ RUNNING";read_start=pf_trace_now();}
        dirty=true;
    }
    else if(a==6&&!pending&&attached){check_presence();dirty=true;}
    pf_status_work_result result;
    if(pending&&pf_status_worker_take(&worker,&result)){
        pending=false;observe_duration(read_start,&read_max);
        if(cancelled){drain=result.outcome==PF_STATUS_WORK_CANCELLED?"DRAINED":"TERMINAL";stop_worker();}
        else if(result.ticket==ticket&&result.view==PF_POLL_WIFI&&result.outcome==PF_STATUS_WORK_OK){
            if(completed<9999)completed++;
            state="STATUS PASS";
        }else state="STATUS FAILED";
        if(!cancelled&&worker.initialized){const char *saved=state;stop_worker();state=saved;}
        dirty=true;
    }
    /* At most four redraws per second during idle; frame callbacks keep running. */
    static uint64_t last_draw;
    uint64_t now=pf_trace_now();
    if(dirty||!now||now<last_draw||now-last_draw>=250){draw();last_draw=now;}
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
