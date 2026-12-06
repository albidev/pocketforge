#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <string.h>
static unsigned logs;
static void logger(int level,const char *fmt,...){char b[128];va_list ap;va_start(ap,fmt);vsnprintf(b,sizeof b,fmt,ap);va_end(ap);assert(level==1&&strncmp(b,"PF-000 ",7)==0);logs++;}
struct log_callback {void (*log)(int,const char *,...);};
static unsigned frames,polls,shutdowns; static bool accept=true,a,b; static uint16_t pixel;
static bool env(unsigned cmd,void *p){if(cmd==27){((struct log_callback*)p)->log=logger;return true;}if(cmd==10){assert(*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565);return accept;}if(cmd==7){shutdowns++;return true;}return false;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);pixel=((const uint16_t*)p)[380*w+48];frames++;}
static void poll(void){polls++;}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned id){assert(p==0&&d==1&&i==0);return id==8?a:id==0?b:0;}
int main(int argc,char **argv){
 assert(argc==2);void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
 #define GET(ret,n,args) ret (*n) args = (ret (*) args)dlsym(h,#n);assert(n)
 GET(unsigned,retro_api_version,(void));GET(void,retro_init,(void));GET(void,retro_deinit,(void));
 GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
 GET(void,retro_set_input_poll,(retro_input_poll_t));GET(void,retro_set_input_state,(retro_input_state_t));
 GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));GET(void,retro_unload_game,(void));
 assert(retro_api_version()==1);retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_poll(poll);retro_set_input_state(input);
 retro_run();assert(!frames);assert(!retro_load_game(NULL));struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
 assert(retro_load_game(&g));retro_run();uint16_t before=pixel;a=true;retro_run();assert(pixel!=before&&frames==2&&polls==2);
 b=true;retro_run();retro_run();assert(shutdowns==1);retro_unload_game();retro_run();assert(frames==4);
 accept=false;a=false;b=false;assert(retro_load_game(&g));retro_run();assert(frames==5);retro_unload_game();retro_deinit();assert(logs==10);retro_set_environment(NULL);retro_init();assert(retro_load_game(&g));retro_run();retro_unload_game();retro_deinit();assert(logs==10);dlclose(h);puts("PF-000 lifecycle PASS");return 0;
}
