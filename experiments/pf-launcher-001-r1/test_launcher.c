#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "pf_launcher.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
static char keypath[]="/tmp/pf-launcher-test.XXXXXX";
static int id=-1;
static uint16_t screen[640*480];
static uint32_t expected_pixels[640*480];
static pf_launcher oracle;
static unsigned frames,polls,lr,reads;
static bool rgb=true;
static void cleanup(void){if(id>=0)(void)shmctl(id,IPC_RMID,NULL);(void)unlink(keypath);}
static bool env(unsigned cmd,void *p){assert(cmd!=7);if(cmd==10){assert(*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565);return rgb;}return false;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);memcpy(screen,p,sizeof screen);frames++;}
static void poll(void){polls++;}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){assert(p==0&&d==1&&i==0&&k<16);reads++;return (lr>>k)&1u;}
static void compare(void){
    pf_surface s={expected_pixels,640,480,640};pf_launcher_draw(&s,&oracle);
    for(size_t i=0;i<640u*480u;i++){
        uint32_t c=expected_pixels[i];unsigned r=(c>>19)&31,g=(c>>10)&63,b=(c>>3)&31;
        assert(screen[i]==(rgb?((r<<11)|(g<<5)|b):((r<<10)|((g>>1)<<5)|b)));
    }
}
static unsigned attachments(void){struct shmid_ds ds;assert(!shmctl(id,IPC_STAT,&ds));return (unsigned)ds.shm_nattch;}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);int fd=mkstemp(keypath);assert(fd>=0&&!close(fd));assert(!atexit(cleanup));assert(!setenv("PF_LAUNCHER_TEST_PATH",keypath,1));key_t key=ftok(keypath,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));GET(void,retro_set_input_poll,(retro_input_poll_t));GET(void,retro_set_input_state,(retro_input_state_t));GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));GET(void,retro_unload_game,(void));GET(void,retro_reset,(void));
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_poll(poll);retro_set_input_state(input);
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};retro_run();assert(!frames);assert(!retro_load_game(NULL));
    assert(retro_load_game(&g));retro_run();compare();assert(shmget(key,0,0)<0);
    lr=1u<<8;retro_run();pf_launcher_input(&oracle,PF_ACCEPT);compare();retro_run();compare();lr=0;retro_run();lr=1;retro_run();pf_launcher_input(&oracle,PF_BACK);compare();retro_unload_game();
    id=shmget(key,8,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);volatile uint32_t *p=shmat(id,NULL,0);assert(p!=(void*)-1);p[0]=0;p[1]=0;
    memset(&oracle,0,sizeof oracle);assert(retro_load_game(&g));assert(attachments()==2);unsigned oldreads=reads;retro_run();compare();
    /* For every home card open and return. Oracle is the unmodified SDK. */
    const unsigned bits[]={13,14,5,13,14,7,6,13,14,5,13,14};
    const pf_action actions[]={PF_ACCEPT,PF_BACK,PF_RIGHT,PF_ACCEPT,PF_BACK,PF_LEFT,PF_DOWN,PF_ACCEPT,PF_BACK,PF_RIGHT,PF_ACCEPT,PF_BACK};
    lr=0xffff; /* Deliberately conflicting aliased input must not be queried. */
    for(unsigned i=0;i<sizeof bits/sizeof bits[0];i++){
        p[0]=1u<<bits[i];retro_run();pf_launcher_input(&oracle,actions[i]);compare();retro_run();compare();p[0]=0;retro_run();compare();
    }
    assert(reads==oldreads);
    p[0]=1u<<12;retro_run();compare();p[0]=0;retro_run();
    p[0]=(1u<<16)|(1u<<13);retro_run();compare();p[0]=1u<<13;retro_run();compare();p[0]=0;retro_run();
    p[0]=(1u<<0)|(1u<<3)|(1u<<13);retro_run();compare();p[0]=0;retro_run();
    retro_reset();memset(&oracle,0,sizeof oracle);retro_run();compare();
    retro_unload_game();assert(attachments()==1);unsigned n=frames;retro_run();assert(frames==n);
    rgb=false;assert(retro_load_game(&g));retro_run();compare();retro_deinit();assert(attachments()==1);
    assert(!shmdt((const void*)p));assert(!attachments());assert(!shmctl(id,IPC_RMID,NULL));id=-1;
    assert(frames==polls);assert(!dlclose(h));puts("PASS real SDK frame parity, four modes, fallback, native precedence, held keys, stock modifiers, reset/unload/relaunch and RGB1555");
    return 0;
}
