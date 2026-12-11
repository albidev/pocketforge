#include "retro.h"
#include "input_ipc.h"
#include "controls.h"
#include "pf_launcher.h"
#include "usb_discovery.h"
#include <string.h>
#ifdef PF_R2_TIMING_DIAG
#include <sys/time.h>
#include "status_timing.h"
#endif
#ifdef PF_LAUNCHER_TEST
#include <stdlib.h>
#endif
#define API __attribute__((visibility("default")))
#define W 640u
#define H 480u
_Static_assert(PF_UP==0 && PF_DOWN==1 && PF_LEFT==2 && PF_RIGHT==3 &&
               PF_ACCEPT==4 && PF_BACK==5 && PF_SEARCH==6 &&
               PF_PAGE_PREV==7 && PF_PAGE_NEXT==8 && PF_ACTION_COUNT==9,
               "SDK action order changed");
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_input_state_t input;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t sample;
static uint32_t pixels[W*H];
static uint16_t frame[W*H];
static int16_t silence[1600];
static pf_launcher launcher;
static pf_connected_menu connected;
static pf_catalog catalog;
#define MATCH_CAP 16384u
static uint32_t matches[MATCH_CAP];
#ifndef PF_LAUNCHER_TEST
static char catalog_path[1024];
#endif
static bool catalog_ready;
static void open_catalog(const struct retro_game_info *g) {
    const char *path = NULL;
#ifdef PF_LAUNCHER_TEST
    (void)g;
    path=getenv("PF_LAUNCHER_TEST_CATALOG");
#else
    const char suffix[]="/FC/PocketForge.nes";
    const char tail[]="/cubegm/cores/pocketforge.pfc";
    if(g && g->path && g->path[0]=='/') {
        size_t n=strlen(g->path), k=sizeof suffix-1;
        if(n>k && !strcmp(g->path+n-k,suffix) && n-k+sizeof tail<=sizeof catalog_path) {
            memcpy(catalog_path,g->path,n-k);
            memcpy(catalog_path+n-k,tail,sizeof tail);
            path=catalog_path;
        }
    }
    if(!path)path="/mnt/sdcard/cubegm/cores/pocketforge.pfc";
#endif
    catalog_ready=path && pf_catalog_open(&catalog,path);
    if(catalog_ready && catalog.count>MATCH_CAP){pf_catalog_close(&catalog);catalog_ready=false;}
}
static pf_surface surface={pixels,W,H,W};
static struct pf_input_ipc ipc;
static struct pf_nav nav;
static bool loaded,attached,dirty;
static enum retro_pixel_format format;
#ifdef PF_R2_TIMING_DIAG
static pf_status_timing timing;
static unsigned timing_page(void){
    return launcher.connected_menu&&launcher.selected==PF_MODE_CONNECTED&&launcher.opened&&
        connected.page>=7&&connected.page<=9?connected.page:0;
}
static pf_timing_stamp timing_stamp(void){
    struct timeval t={0};
    if(gettimeofday(&t,0)!=0)return (pf_timing_stamp){0};
    return (pf_timing_stamp){1,(int64_t)t.tv_sec,(int32_t)t.tv_usec};
}
#endif
static void close_session(void){
    loaded=false; attached=false;
#ifdef PF_R2_TIMING_DIAG
    timing=(pf_status_timing){0};
#endif
    launcher.connected_menu=NULL;
    memset(&connected,0,sizeof connected);
    launcher.catalog=NULL; launcher.matches=NULL; launcher.match_capacity=0;
    pf_catalog_close(&catalog); catalog_ready=false;
    (void)pf_input_detach(&ipc);
}
static void reset_launcher(void){
#ifdef PF_R2_TIMING_DIAG
    timing=(pf_status_timing){0};
#endif
    memset(&launcher,0,sizeof launcher);
    memset(&connected,0,sizeof connected);
#ifdef PF_LAUNCHER_TEST
    if(getenv("PF_R2_USB_ROOT"))
#endif
    {
        connected.usb_discovery_only=1;
        connected.focus=4;
        launcher.connected_menu=&connected;
    }
    nav=(struct pf_nav){0}; dirty=true;
    if(catalog_ready){launcher.catalog=&catalog;launcher.matches=matches;launcher.match_capacity=MATCH_CAP;}
    /* No emulator map, process adapter, registry or persistence. Play remains disabled. */
}
static void draw(void){
    pf_launcher_draw(&surface,&launcher);
#ifdef PF_R2_TIMING_DIAG
    if(timing_page())pf_status_timing_draw(&surface,&timing);
#endif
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
API void retro_set_audio_sample(retro_audio_sample_t cb){sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){input=cb;}
API void retro_init(void){close_session();reset_launcher();}
API void retro_deinit(void){close_session();}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge Connected Lab","0.3.7","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();reset_launcher();
    if(!g||!video||ipc.words)return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env||!env(10,&format))format=RETRO_PIXEL_FORMAT_0RGB1555;
#ifdef PF_LAUNCHER_TEST
    const char *path=getenv("PF_LAUNCHER_TEST_PATH");
#else
    const char *path="/tmp/joy_key";
#endif
    attached=pf_input_attach(&ipc,path);
    open_catalog(g);reset_launcher();
    loaded=true;return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){reset_launcher();}
API void retro_run(void){
    if(!loaded||!video)return;
    if(poll)poll();
    struct pf_input_sample s={0};
    if(attached&&!pf_input_sample(&ipc,&s)){attached=false;(void)pf_input_detach(&ipc);}
    unsigned lr=0;
    if(!attached&&input)for(unsigned i=0;i<16;i++)if(input(0,1,0,i))lr|=1u<<i;
    int a=pf_nav_step(&nav,attached,s.word0,lr);
    if(a!=PF_NAV_NONE){
#ifdef PF_R2_TIMING_DIAG
        unsigned prior=timing_page();
#endif
        pf_launcher_input(&launcher,(pf_action)a);dirty=true;
#ifdef PF_R2_TIMING_DIAG
        if(prior!=timing_page())timing=(pf_status_timing){0};
#endif
    }
    if(launcher.connected_menu&&launcher.selected==PF_MODE_CONNECTED&&launcher.opened&&
       (connected.page==5||(connected.page>=7&&connected.page<=9))&&connected.usb_refresh_requested){
        pf_usb_snapshot (*scan)(const char*,const char*,const char*,const char*)=
            connected.page==9?pf_usb_wifi_detail:
            connected.page>=7?pf_usb_net_status:
            connected.usb_detail_page==4?pf_usb_led_test:
            connected.usb_detail_page==3?pf_usb_live_descriptor:
            connected.usb_detail_page==2?pf_usb_probe:pf_usb_discover;
#ifdef PF_R2_TIMING_DIAG
        pf_timing_stamp before=timing_page()?timing_stamp():(pf_timing_stamp){0};
#endif
#ifdef PF_LAUNCHER_TEST
        connected.usb=scan(getenv("PF_R2_USB_ROOT"),getenv("PF_R2_DEV_ROOT"),
                                      getenv("PF_R2_DRIVER_ROOT"),getenv("PF_R2_MODULE_ROOT"));
#else
        connected.usb=scan("/sys/bus/usb/devices","/dev",
                                      "/sys/bus/usb/drivers","/sys/module");
#endif
#ifdef PF_R2_TIMING_DIAG
        if(timing_page())timing=pf_status_timing_measure(before,timing_stamp(),connected.usb.usbfs_closed);
#endif
        connected.usb_refresh_requested=0;dirty=true;
    }
    if(dirty)draw();
    video(frame,W,H,W*sizeof(uint16_t));
    if(audio)(void)audio(silence,800);
    else if(sample)for(unsigned i=0;i<800;i++)sample(0,0);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
