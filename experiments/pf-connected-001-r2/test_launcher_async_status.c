#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "pf_launcher.h"
#include "usb_discovery.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static uint16_t frame[640*480];
static uint32_t pixels[640*480];
static pf_launcher oracle;
static pf_connected_menu menu;
static unsigned keys;
static bool rgb=true;
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565&&rgb;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);memcpy(frame,p,sizeof frame);}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){assert(p==0&&d==1&&i==0&&k<16);return (keys>>k)&1u;}
static int matches_frame(void){
    pf_surface s={pixels,640,480,640};pf_launcher_draw(&s,&oracle);
    for(size_t i=0;i<640u*480u;i++){
        uint32_t c=pixels[i];unsigned r=(c>>19)&31,g=(c>>10)&63,b=(c>>3)&31;
        if(frame[i]!=(rgb?((r<<11)|(g<<5)|b):((r<<10)|((g>>1)<<5)|b)))return 0;
    }
    return 1;
}
static void compare(void){assert(matches_frame());}
static void reset_oracle(void){
    memset(&oracle,0,sizeof oracle);memset(&menu,0,sizeof menu);
    menu.usb_discovery_only=1;menu.focus=4;oracle.connected_menu=&menu;
}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==3);
    char usb[512],dev[512],drivers[512],modules[512],missing[]="/tmp/pf-r2-test.XXXXXX";
    int n=snprintf(usb,sizeof usb,"%s/usb",argv[2]);assert(n>0&&n<(int)sizeof usb);
    n=snprintf(dev,sizeof dev,"%s/dev",argv[2]);assert(n>0&&n<(int)sizeof dev);
    n=snprintf(drivers,sizeof drivers,"%s/drivers",argv[2]);assert(n>0&&n<(int)sizeof drivers);
    n=snprintf(modules,sizeof modules,"%s/modules",argv[2]);assert(n>0&&n<(int)sizeof modules);
    int fd=mkstemp(missing);assert(fd>=0&&!close(fd)&&!unlink(missing));
    assert(!setenv("PF_LAUNCHER_TEST_PATH",missing,1));
    assert(!unsetenv("PF_LAUNCHER_TEST_CATALOG"));
    assert(!setenv("PF_R2_USB_ROOT",usb,1)&&!setenv("PF_R2_DEV_ROOT",dev,1));
    assert(!setenv("PF_R2_DRIVER_ROOT",drivers,1)&&!setenv("PF_R2_MODULE_ROOT",modules,1));
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));
    GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
    GET(void,retro_set_input_state,(retro_input_state_t));GET(bool,retro_load_game,(const struct retro_game_info*));
    GET(void,retro_run,(void));GET(void,retro_reset,(void));GET(void,retro_unload_game,(void));
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_state(input);
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    reset_oracle();assert(retro_load_game(&g));retro_run();compare();
    GET(void,pf_test_async_prepare,(int));GET(void,pf_test_async_release,(void));
    GET(int,pf_test_async_entered,(void));GET(int,pf_test_async_calls,(void));
    const struct timespec delay={0,1000000};
#define RAW(id) do {keys=1u<<(id);retro_run();keys=0;retro_run();} while(0)
#define NAV(id,action) do {pf_launcher_input(&oracle,(action));RAW(id);compare();} while(0)
#define WAIT_ENTERED() do {for(unsigned i=0;i<5000&&!pf_test_async_entered();i++)nanosleep(&delay,0);assert(pf_test_async_entered());} while(0)
#define BEGIN(mode) do {pf_test_async_prepare(mode);menu.usb=(pf_usb_snapshot){0};menu.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_READING,0};RAW(8);WAIT_ENTERED();compare();} while(0)
#define DRAIN() do {pf_test_async_release();for(unsigned i=0;i<5000;i++){retro_run();if(matches_frame())break;nanosleep(&delay,0);}compare();} while(0)
#define VALID() do {menu.status_ui=(pf_status_ui){0};menu.usb=(pf_usb_snapshot){.candidate=PF_USB_UNKNOWN,.net_result=PF_NET_VALID,.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP}};if(menu.page==9)menu.usb.wifi_detail=(pf_wifi_detail){.ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,.dns=0xc0000201u,.rssi=60,.auth=1};} while(0)
    NAV(7,PF_RIGHT);NAV(5,PF_DOWN);NAV(8,PF_ACCEPT);
    assert(oracle.selected==PF_MODE_CONNECTED&&oracle.opened&&menu.page==0&&menu.focus==4);
    NAV(4,PF_UP);NAV(4,PF_UP);NAV(4,PF_UP);NAV(4,PF_UP);NAV(8,PF_ACCEPT);
    assert(menu.page==7);
    for(unsigned i=0;i<20;i++)retro_run();
    compare();assert(!pf_test_async_calls());
    BEGIN(0);assert(pf_test_async_calls()==1);
    RAW(8);compare();RAW(7);compare();assert(pf_test_async_calls()==1);
    VALID();DRAIN();assert(pf_test_async_calls()==1);
    for(unsigned i=0;i<20;i++)retro_run();
    compare();assert(pf_test_async_calls()==1);
    NAV(7,PF_RIGHT);assert(menu.page==9);
    BEGIN(0);assert(pf_test_async_calls()==2);
    menu.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_DRAINING,0};RAW(0);compare();
    RAW(6);compare();RAW(8);compare();assert(pf_test_async_calls()==2);
    menu.status_ui=(pf_status_ui){0};DRAIN();compare();
    BEGIN(0);VALID();DRAIN();assert(pf_test_async_calls()==3);
    for(int mode=1;mode<=2;mode++){
        BEGIN(mode);menu.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_FAILED,0};DRAIN();
        assert(pf_test_async_calls()==3+mode);
    }
    NAV(0,PF_BACK);NAV(0,PF_BACK);assert(menu.page==0);
    NAV(5,PF_DOWN);NAV(8,PF_ACCEPT);assert(menu.page==8);
    BEGIN(0);VALID();DRAIN();assert(pf_test_async_calls()==6);
    NAV(0,PF_BACK);NAV(0,PF_BACK);assert(!oracle.opened);
    retro_reset();reset_oracle();retro_run();compare();
    retro_unload_game();rgb=false;assert(retro_load_game(&g));retro_run();compare();
    retro_deinit();assert(!dlclose(h));
    puts("PASS manual async launcher: all status views, single flight, cancel/drain, failure, no auto and normal navigation");
    return 0;
}
