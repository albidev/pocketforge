#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>
#include <unistd.h>
static char keypath[]="/tmp/pf-session-test.XXXXXX";
static int id=-1;
static volatile uint32_t *words;
static void cleanup(void){
    if(words)(void)shmdt((const void *)words);
    if(id>=0)(void)shmctl(id,IPC_RMID,0);
    (void)unlink(keypath);
}
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);
    int fd=mkstemp(keypath);assert(fd>=0&&!close(fd)&&!atexit(cleanup));
    key_t key=ftok(keypath,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    id=shmget(key,8,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);
    void *p=shmat(id,0,0);assert(p!=(void *)-1);words=p;words[0]=words[1]=0;
    assert(!setenv("PF_LAUNCHER_TEST_PATH",keypath,1));
    assert(!setenv("PF_R2_USB_ROOT",keypath,1));
    assert(!unsetenv("PF_LAUNCHER_TEST_CATALOG"));
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));
    GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
    GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));
    GET(void,retro_unload_game,(void));
    GET(void,pf_test_async_prepare,(int));GET(void,pf_test_async_release,(void));
    GET(int,pf_test_async_entered,(void));GET(int,pf_test_async_calls,(void));
    GET(void,pf_test_auto_lifecycle,(int,int,int,uint64_t));
    GET(int,pf_test_auto_pending,(void));GET(int,pf_test_session_active,(void));GET(int,pf_test_manual_pending,(void));
    const struct timespec delay={0,1000000};
#define PRESS(bit) do {words[0]=UINT32_C(1)<<(bit);retro_run();words[0]=0;retro_run();} while(0)
#define TICK(v,a,b,t) do {pf_test_auto_lifecycle(v,a,b,t);retro_run();} while(0)
#define ENTERED() do {for(unsigned i=0;i<5000&&!pf_test_async_entered();i++)nanosleep(&delay,0);assert(pf_test_async_entered());} while(0)
#define DRAIN() do {pf_test_async_release();for(unsigned i=0;i<5000&&(pf_test_auto_pending()||pf_test_manual_pending());i++){retro_run();nanosleep(&delay,0);}assert(!pf_test_auto_pending()&&!pf_test_manual_pending());retro_run();} while(0)
    retro_set_environment(env);retro_set_video_refresh(video);retro_init();
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    assert(retro_load_game(&g));retro_run();
    /* Native right, down, A -> Connected. Four up -> Wi-Fi, A opens. */
    PRESS(5);PRESS(6);PRESS(13);
    PRESS(4);PRESS(4);PRESS(4);PRESS(4);PRESS(13);
    PRESS(15);assert(!pf_test_session_active()&&!pf_test_async_calls());
    TICK(1,1,1,1000);TICK(1,1,1,6000);
    assert(!pf_test_session_active()&&!pf_test_async_calls());
    pf_test_async_prepare(0);PRESS(13);ENTERED();
    assert(pf_test_manual_pending()&&!pf_test_session_active());DRAIN();
    assert(pf_test_async_calls()==1);

    pf_test_async_prepare(0);PRESS(15);ENTERED();
    assert(pf_test_session_active()&&pf_test_auto_pending());DRAIN();
    assert(pf_test_async_calls()==2);
    for(uint64_t t=7000;t<11000;t+=1000)TICK(1,1,1,t);
    assert(pf_test_async_calls()==2);
    pf_test_async_prepare(0);TICK(1,1,1,11000);ENTERED();
    assert(pf_test_async_calls()==3);
    PRESS(13);assert(pf_test_async_calls()==3);
    PRESS(15);assert(!pf_test_session_active()&&pf_test_auto_pending());
    DRAIN();TICK(1,1,1,12000);assert(pf_test_async_calls()==3);

    pf_test_async_prepare(1);PRESS(15);ENTERED();DRAIN();
    assert(!pf_test_session_active()&&pf_test_async_calls()==4);
    TICK(1,1,1,13000);assert(pf_test_async_calls()==4);
    pf_test_async_prepare(0);PRESS(15);ENTERED();
    TICK(1,0,1,13001);assert(!pf_test_session_active());DRAIN();
    TICK(1,1,1,14000);assert(pf_test_async_calls()==5&&!pf_test_session_active());

    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    TICK(1,1,1,16001);assert(!pf_test_session_active()&&pf_test_async_calls()==6);
    pf_test_async_prepare(0);PRESS(15);ENTERED();
    PRESS(5);assert(!pf_test_session_active());DRAIN();
    assert(pf_test_async_calls()==7);
    retro_unload_game();retro_deinit();assert(!dlclose(h));
    puts("PASS native Y session: manual A, explicit start, cadence, stop/drain, error, sleep, gap and navigation");
    return 0;
}
