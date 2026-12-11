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

static uint16_t frame[640*480];
static uint32_t pixels[640*480];
static pf_launcher oracle;
static pf_connected_menu menu;
static unsigned keys;
static bool rgb=true;
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565&&rgb;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);memcpy(frame,p,sizeof frame);}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){assert(p==0&&d==1&&i==0&&k<16);return (keys>>k)&1u;}
static void compare(void){
    pf_surface s={pixels,640,480,640};pf_launcher_draw(&s,&oracle);
    for(size_t i=0;i<640u*480u;i++){
        uint32_t c=pixels[i];unsigned r=(c>>19)&31,g=(c>>10)&63,b=(c>>3)&31;
        assert(frame[i]==(rgb?((r<<11)|(g<<5)|b):((r<<10)|((g>>1)<<5)|b)));
    }
}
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
#define PRESS(id,action) do { \
    keys=1u<<(id);retro_run();pf_launcher_input(&oracle,(action)); \
    if(menu.usb_refresh_requested){menu.usb=(menu.page==9?pf_usb_wifi_detail:menu.page>=7?pf_usb_net_status:menu.usb_detail_page==4?pf_usb_led_test:menu.usb_detail_page==3?pf_usb_live_descriptor:menu.usb_detail_page==2?pf_usb_probe:pf_usb_discover)(getenv("PF_R2_USB_ROOT"),getenv("PF_R2_DEV_ROOT"),getenv("PF_R2_DRIVER_ROOT"),getenv("PF_R2_MODULE_ROOT"));menu.usb_refresh_requested=0;} \
    compare();keys=0;retro_run();compare(); \
} while(0)
    PRESS(7,PF_RIGHT);PRESS(5,PF_DOWN);PRESS(8,PF_ACCEPT);
    assert(oracle.selected==PF_MODE_CONNECTED&&oracle.opened&&menu.page==0&&menu.focus==4);
    PRESS(4,PF_UP);PRESS(8,PF_ACCEPT);assert(menu.page==0);
    PRESS(4,PF_UP);PRESS(8,PF_ACCEPT);assert(menu.page==0);
    PRESS(4,PF_UP);PRESS(8,PF_ACCEPT);assert(menu.page==8&&menu.focus==1);
    assert(menu.usb.net_result==PF_NET_NOT_TESTED&&!menu.usb_refresh_requested);
    PRESS(8,PF_ACCEPT);assert(menu.usb.net_result==PF_NET_UNAVAILABLE);
    assert(menu.usb.net.tailnet==PF_CONN_UNKNOWN);
    PRESS(0,PF_BACK);assert(menu.page==0&&menu.focus==1&&menu.usb.net_result==PF_NET_NOT_TESTED);
    PRESS(4,PF_UP);PRESS(8,PF_ACCEPT);assert(menu.page==7&&menu.focus==0);
    PRESS(7,PF_RIGHT);assert(menu.page==9&&menu.usb.net_result==PF_NET_NOT_TESTED);
    PRESS(8,PF_ACCEPT);assert(menu.usb.net_result==PF_NET_UNAVAILABLE&&menu.usb.wifi_detail.ip==0);
    PRESS(6,PF_LEFT);assert(menu.page==7&&menu.usb.net_result==PF_NET_NOT_TESTED);
    PRESS(7,PF_RIGHT);assert(menu.page==9);
    PRESS(0,PF_BACK);assert(menu.page==7);
    PRESS(0,PF_BACK);assert(menu.page==0&&menu.focus==0);
    PRESS(5,PF_DOWN);PRESS(5,PF_DOWN);PRESS(5,PF_DOWN);PRESS(5,PF_DOWN);PRESS(8,PF_ACCEPT);
    assert(menu.page==5&&menu.usb.candidate==PF_USB_PRESENT&&menu.usb.cdc_binding==PF_USB_PRESENT);
    assert(menu.usb.cdc_interface==PF_USB_PRESENT&&menu.usb.cdc_driver==PF_USB_PRESENT&&menu.usb.cdc_module==PF_USB_PRESENT);
    PRESS(7,PF_RIGHT);assert(menu.page==5&&menu.usb_detail_page==1);
    assert(menu.usb.usbfs_root==PF_USB_PRESENT&&menu.usb.usbfs_address==PF_USB_PRESENT);
    assert(menu.usb.usbfs_path==PF_USB_PRESENT&&menu.usb.usbfs_descriptor==PF_USB_PRESENT);
    PRESS(6,PF_LEFT);assert(menu.usb_detail_page==0);
    PRESS(7,PF_RIGHT);assert(menu.usb_detail_page==1);
    PRESS(7,PF_RIGHT);assert(menu.usb_detail_page==2&&menu.usb.usbfs_node_match==PF_USB_UNTESTED);
    PRESS(8,PF_ACCEPT);
#if defined(__linux__)
    assert(menu.usb.usbfs_node_match==PF_USB_ABSENT);
#else
    assert(menu.usb.usbfs_node_match==PF_USB_UNAVAILABLE);
#endif
    assert(menu.usb.usbfs_open==PF_USB_UNTESTED);
    PRESS(7,PF_RIGHT);assert(menu.usb_detail_page==3&&menu.usb.usbfs_live_descriptor==PF_USB_UNTESTED);
    assert(menu.usb.usbfs_open==PF_USB_UNTESTED);
    PRESS(8,PF_ACCEPT);assert(menu.usb.usbfs_live_descriptor==PF_USB_UNTESTED);
    assert(menu.usb.usbfs_open==PF_USB_UNTESTED);
    PRESS(7,PF_RIGHT);assert(menu.usb_detail_page==4&&menu.usb.led_request==PF_USB_UNTESTED);
    PRESS(8,PF_ACCEPT);assert(menu.usb.led_request!=PF_USB_PRESENT&&menu.usb.led_ack==PF_USB_UNTESTED);
    assert(menu.usb.usbfs_open==PF_USB_UNTESTED&&menu.usb.led_release==PF_USB_UNTESTED);
    PRESS(6,PF_LEFT);assert(menu.usb_detail_page==3&&menu.usb.led_request==PF_USB_UNTESTED);
    PRESS(6,PF_LEFT);assert(menu.usb_detail_page==2&&menu.usb.usbfs_live_descriptor==PF_USB_UNTESTED);
    PRESS(6,PF_LEFT);assert(menu.usb_detail_page==1&&menu.usb.usbfs_node_match==PF_USB_UNTESTED);
    /* Refresh after inventory becomes unavailable; no stale PASS. */
    assert(!setenv("PF_R2_USB_ROOT",missing,1));
    assert(!setenv("PF_R2_DRIVER_ROOT",missing,1)&&!setenv("PF_R2_MODULE_ROOT",missing,1));
    PRESS(8,PF_ACCEPT);assert(menu.usb.inventory==PF_USB_UNAVAILABLE&&menu.usb.candidate==PF_USB_UNKNOWN);
    assert(menu.usb.cdc_interface==PF_USB_UNKNOWN&&menu.usb.cdc_driver==PF_USB_UNAVAILABLE&&menu.usb.cdc_module==PF_USB_UNAVAILABLE);
    assert(menu.usb.usbfs_path==PF_USB_UNKNOWN&&menu.usb.usbfs_descriptor==PF_USB_UNKNOWN);
    PRESS(0,PF_BACK);assert(menu.page==0&&menu.usb_detail_page==0);PRESS(0,PF_BACK);assert(!oracle.opened);
    retro_reset();reset_oracle();retro_run();compare();
    retro_unload_game();rgb=false;assert(retro_load_game(&g));retro_run();compare();
    retro_deinit();assert(!dlclose(h));puts("PASS shared Connected UI, disabled actions, refresh, B, reset and RGB1555");return 0;
}
