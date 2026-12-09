#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "pf_launcher.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static uint16_t frame[640*480];
static uint32_t pix[640*480], matches[16384];
static pf_launcher oracle;
static unsigned keys;
static bool env(unsigned cmd,void *p){assert(cmd!=7);return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);memcpy(frame,p,sizeof frame);}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){assert(p==0&&d==1&&i==0&&k<16);return (keys>>k)&1u;}
static void compare(void){pf_surface s={pix,640,480,640};pf_launcher_draw(&s,&oracle);for(size_t i=0;i<640u*480u;i++){uint32_t c=pix[i];assert(frame[i]==(((c>>19)&31u)<<11|((c>>10)&63u)<<5|((c>>3)&31u)));}}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==3);char missing[]="/tmp/pf-catalog-test.XXXXXX";int fd=mkstemp(missing);assert(fd>=0&&!close(fd)&&!unlink(missing));assert(!setenv("PF_LAUNCHER_TEST_PATH",missing,1));assert(!setenv("PF_LAUNCHER_TEST_CATALOG",argv[2],1));
    pf_catalog c={0};assert(pf_catalog_open(&c,argv[2])&&c.count==3);oracle.catalog=&c;oracle.matches=matches;oracle.match_capacity=16384;
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));GET(void,retro_set_input_state,(retro_input_state_t));GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));GET(void,retro_unload_game,(void));GET(void,retro_reset,(void));
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_state(input);struct retro_game_info g={"synthetic.nes",NULL,0,NULL};assert(retro_load_game(&g));retro_run();compare();
#define PRESS(id,action) do {keys=1u<<(id);retro_run();pf_launcher_input(&oracle,(action));compare();keys=0;retro_run();compare();} while(0)
    PRESS(8,PF_ACCEPT);assert(pf_launcher_screen(&oracle)==PF_SCREEN_PLATFORMS);
    PRESS(8,PF_ACCEPT);assert(pf_launcher_screen(&oracle)==PF_SCREEN_GAMES);
    PRESS(8,PF_ACCEPT);assert(pf_launcher_screen(&oracle)==PF_SCREEN_DETAILS);
    PRESS(8,PF_ACCEPT);assert(!oracle.play_requested&&pf_launcher_screen(&oracle)==PF_SCREEN_DETAILS);
    PRESS(0,PF_BACK);assert(pf_launcher_screen(&oracle)==PF_SCREEN_GAMES);
    PRESS(4,PF_UP);PRESS(8,PF_ACCEPT);assert(pf_launcher_screen(&oracle)==PF_SCREEN_SEARCH);
    PRESS(0,PF_BACK);assert(pf_launcher_screen(&oracle)==PF_SCREEN_GAMES);
    PRESS(0,PF_BACK);assert(pf_launcher_screen(&oracle)==PF_SCREEN_PLATFORMS);
    PRESS(0,PF_BACK);assert(pf_launcher_screen(&oracle)==PF_SCREEN_HOME);
    retro_reset();memset(&oracle,0,sizeof oracle);oracle.catalog=&c;oracle.matches=matches;oracle.match_capacity=16384;retro_run();compare();
    retro_unload_game();assert(retro_load_game(&g));retro_run();compare();retro_deinit();pf_catalog_close(&c);assert(!dlclose(h));puts("PASS catalog flow, search, details, disabled Play, reset and relaunch frame parity");return 0;
}
