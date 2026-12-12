#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "sleep_observer.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>
#include <unistd.h>
static char keypath[]="/tmp/pf-session-test.XXXXXX";
static int id=-1,sleep_id=-1;
static char sleep_path[]="/tmp/pf-guard-test.XXXXXX";
static volatile uint32_t *sleep_word;
static volatile uint32_t *words;
static void cleanup(void){
    if(words)(void)shmdt((const void *)words);
    if(id>=0)(void)shmctl(id,IPC_RMID,0);
    (void)unlink(keypath);
    if(sleep_word)(void)shmdt((const void *)sleep_word);
    if(sleep_id>=0)(void)shmctl(sleep_id,IPC_RMID,0);
    (void)unlink(sleep_path);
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
    fd=mkstemp(sleep_path);assert(fd>=0&&!close(fd));
    key=ftok(sleep_path,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    sleep_id=shmget(key,4,IPC_CREAT|IPC_EXCL|0600);assert(sleep_id>=0);
    p=shmat(sleep_id,0,0);assert(p!=(void *)-1);sleep_word=p;*sleep_word=0;
    assert(!setenv("PF_SLEEP_TEST_PATH",sleep_path,1));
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
    GET(int,pf_test_guard_flag,(void));GET(int,pf_test_guard_latched,(void));GET(int,pf_test_status_valid,(void));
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
    assert(pf_test_guard_flag()==PF_SLEEP_FLAG_CLEAR);
    TICK(1,1,1,1000);
    /* Both transitions must be recorded with no retro_run calls.
     * Test accessors only inspect the thread's cached observation. */
#define WAIT_FLAG(flag) do {for(unsigned i=0;i<5000&&pf_test_guard_flag()!=(flag);i++)nanosleep(&delay,0);assert(pf_test_guard_flag()==(flag));} while(0)
#define SLEEP_WAKE() do {*sleep_word=2;WAIT_FLAG(PF_SLEEP_FLAG_SET);assert(pf_test_guard_latched());*sleep_word=0;WAIT_FLAG(PF_SLEEP_FLAG_CLEAR);assert(pf_test_guard_latched());} while(0)
    pf_test_async_prepare(0);PRESS(13);ENTERED();
    assert(pf_test_manual_pending());SLEEP_WAKE();
    DRAIN();assert(!pf_test_status_valid()&&!pf_test_guard_latched());
    assert(pf_test_async_calls()==1);
    /* A new explicit read is allowed after wake; no replay. */
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    assert(pf_test_status_valid()&&pf_test_async_calls()==2);

    /* Synthetic positive lifecycle provider only. Real provider stays locked. */
    pf_test_async_prepare(0);PRESS(15);ENTERED();
    assert(pf_test_session_active()&&pf_test_auto_pending());
    SLEEP_WAKE();DRAIN();
    assert(!pf_test_session_active()&&!pf_test_status_valid());
    TICK(1,1,1,2000);assert(pf_test_async_calls()==3);
    /* While SET, an explicit action cannot start another request. */
    *sleep_word=2;WAIT_FLAG(PF_SLEEP_FLAG_SET);PRESS(13);PRESS(15);
    assert(pf_test_async_calls()==3);
    *sleep_word=0;WAIT_FLAG(PF_SLEEP_FLAG_CLEAR);retro_run();retro_run();
    assert(!pf_test_session_active());
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_async_calls()==4);
    SLEEP_WAKE();retro_run();assert(!pf_test_session_active()&&!pf_test_status_valid());
    retro_unload_game();assert(pf_test_guard_flag()==PF_SLEEP_UNKNOWN);
    struct shmid_ds ds;assert(!shmctl(sleep_id,IPC_STAT,&ds)&&ds.shm_nattch==1);
    assert(retro_load_game(&g));retro_run();assert(pf_test_guard_flag()==PF_SLEEP_FLAG_CLEAR&&!pf_test_guard_latched());
    retro_unload_game();retro_deinit();assert(!dlclose(h));
    puts("PASS independent sleep veto: manual and auto result discard, no replay, explicit rearm, detach/reload");
    return 0;
}
