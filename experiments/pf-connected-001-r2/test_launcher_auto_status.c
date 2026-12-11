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
    GET(void,pf_test_auto_lifecycle,(int,int,int,uint64_t));
    GET(int,pf_test_auto_pending,(void));
    const struct timespec delay={0,1000000};
#define RAW(id) do {keys=1u<<(id);retro_run();keys=0;retro_run();} while(0)
#define NAV(id,action) do {pf_launcher_input(&oracle,(action));RAW(id);compare();} while(0)
#define TICK(v,a,b,t) do {pf_test_auto_lifecycle(v,a,b,t);retro_run();} while(0)
#define ENTERED() do {for(unsigned i=0;i<5000&&!pf_test_async_entered();i++)nanosleep(&delay,0);assert(pf_test_async_entered());} while(0)
#define PHASE(p) do {menu.usb=(pf_usb_snapshot){.candidate=PF_USB_UNKNOWN};menu.status_ui=(pf_status_ui){p,0};} while(0)
#define LIVE(age) do {PHASE(PF_STATUS_UI_LIVE);menu.status_ui.sample_age_s=(age);menu.usb.net_result=PF_NET_VALID;menu.usb.net=(pf_net_report){PF_CONN_UP,PF_CONN_UP,PF_CONN_UP};if(menu.page==9)menu.usb.wifi_detail=(pf_wifi_detail){.ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,.dns=0xc0000201u,.rssi=60,.auth=1};} while(0)
#define DRAIN() do {pf_test_async_release();for(unsigned i=0;i<5000&&pf_test_auto_pending();i++){retro_run();nanosleep(&delay,0);}assert(!pf_test_auto_pending());compare();} while(0)
    NAV(7,PF_RIGHT);NAV(5,PF_DOWN);NAV(8,PF_ACCEPT);
    assert(menu.focus==4&&oracle.opened);
    NAV(4,PF_UP);NAV(4,PF_UP);NAV(4,PF_UP);NAV(4,PF_UP);NAV(8,PF_ACCEPT);
    assert(menu.page==7);
    TICK(0,1,1,50000);compare();assert(!pf_test_async_calls());

    /* A verified adapter can schedule on the actual foreground view. */
    PHASE(PF_STATUS_UI_WAITING);TICK(1,1,1,51000);compare();
    TICK(1,1,1,55999);compare();assert(!pf_test_async_calls());
    pf_test_async_prepare(0);PHASE(PF_STATUS_UI_REFRESHING);
    TICK(1,1,1,56000);ENTERED();compare();assert(pf_test_auto_pending());
    RAW(8);compare();assert(pf_test_async_calls()==1);
    pf_test_auto_lifecycle(1,1,1,56001);LIVE(0);DRAIN();
    LIVE(2);TICK(1,1,1,58001);compare();assert(pf_test_async_calls()==1);

    /* A second automatic read may become stale; a view change cancels it. */
    pf_test_async_prepare(0);PHASE(PF_STATUS_UI_REFRESHING);
    TICK(1,1,1,61001);ENTERED();compare();assert(pf_test_async_calls()==2);
    PHASE(PF_STATUS_UI_STALE);TICK(1,1,1,71001);compare();
    pf_launcher_input(&oracle,PF_RIGHT);PHASE(PF_STATUS_UI_WAITING);
    RAW(7);compare();assert(menu.page==9&&pf_test_auto_pending());
    DRAIN();assert(pf_test_async_calls()==2);

    /* Explicit A rearms and reads details rather than a summary. */
    pf_test_async_prepare(0);PHASE(PF_STATUS_UI_REFRESHING);RAW(8);ENTERED();compare();
    LIVE(0);DRAIN();assert(pf_test_async_calls()==3);
    PHASE(PF_STATUS_UI_PAUSED);TICK(1,1,0,71002);compare();
    TICK(1,1,1,81002);compare();assert(pf_test_async_calls()==3);
    pf_test_async_prepare(1);PHASE(PF_STATUS_UI_REFRESHING);RAW(8);ENTERED();compare();
    PHASE(PF_STATUS_UI_PAUSED);DRAIN();assert(pf_test_async_calls()==4);
    TICK(1,1,1,91002);compare();assert(pf_test_async_calls()==4);

    /* Losing awake state while a read is outstanding invalidates its result. */
    pf_test_async_prepare(0);PHASE(PF_STATUS_UI_REFRESHING);RAW(8);ENTERED();compare();
    PHASE(PF_STATUS_UI_PAUSED);TICK(1,0,1,91003);compare();DRAIN();
    TICK(1,1,1,101003);compare();assert(pf_test_async_calls()==5);

    /* Withdrawal of the verified gate drains before manual ownership resumes. */
    pf_test_async_prepare(0);PHASE(PF_STATUS_UI_REFRESHING);RAW(8);ENTERED();compare();
    menu.usb=(pf_usb_snapshot){0};menu.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_DRAINING,0};
    TICK(0,0,0,101004);compare();RAW(8);compare();assert(pf_test_async_calls()==6);
    menu.status_ui=(pf_status_ui){0};DRAIN();
    pf_test_async_prepare(0);menu.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_READING,0};
    RAW(8);ENTERED();compare();assert(pf_test_async_calls()==7);
    pf_test_async_release();LIVE(0);menu.status_ui=(pf_status_ui){0};
    for(unsigned i=0;i<5000;i++){retro_run();if(matches_frame())break;nanosleep(&delay,0);}
    compare();TICK(0,1,1,200000);compare();assert(pf_test_async_calls()==7);
    NAV(0,PF_BACK);NAV(0,PF_BACK);NAV(0,PF_BACK);
    TICK(1,1,1,300000);compare();assert(pf_test_async_calls()==7);
    retro_reset();reset_oracle();retro_run();compare();
    retro_unload_game();retro_deinit();assert(!dlclose(h));
    puts("PASS automatic launcher candidate: gate, 5s cadence, stale, view cancellation, board/awake loss, manual fallback");
    return 0;
}
