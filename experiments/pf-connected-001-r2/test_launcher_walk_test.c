#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "sleep_observer.h"
#include "pf_connected.h"
#include "status_session.h"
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
    GET(void,pf_test_async_prepared_count,(unsigned));
    GET(int,pf_test_async_entered,(void));GET(int,pf_test_async_calls,(void));
    GET(void,pf_test_walk_clock,(int,uint64_t));GET(void,pf_test_async_rssi,(unsigned));GET(unsigned,pf_test_walk_rssi,(void));
    GET(unsigned,pf_test_walk_ui,(void));GET(unsigned,pf_test_walk_age,(void));
    GET(unsigned,pf_test_walk_net_result,(void));
    GET(int,pf_test_auto_pending,(void));GET(int,pf_test_session_active,(void));GET(int,pf_test_manual_pending,(void));
    GET(int,pf_test_guard_flag,(void));GET(int,pf_test_guard_latched,(void));GET(int,pf_test_status_valid,(void));
    const struct timespec delay={0,1000000};
#define PRESS(bit) do {words[0]=UINT32_C(1)<<(bit);retro_run();words[0]=0;retro_run();} while(0)
#define TICK(t) do {pf_test_walk_clock(1,t);retro_run();} while(0)
#define ENTERED() do {for(unsigned i=0;i<5000&&!pf_test_async_entered();i++)nanosleep(&delay,0);assert(pf_test_async_entered());} while(0)
#define DRAIN() do {pf_test_async_release();for(unsigned i=0;i<5000&&(pf_test_auto_pending()||pf_test_manual_pending());i++){retro_run();nanosleep(&delay,0);}assert(!pf_test_auto_pending()&&!pf_test_manual_pending());retro_run();} while(0)
    retro_set_environment(env);retro_set_video_refresh(video);retro_init();
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    assert(retro_load_game(&g));retro_run();
    /* Native right, down, A -> Connected. Four up -> Wi-Fi, A opens. */
    PRESS(5);PRESS(6);PRESS(13);
    PRESS(4);PRESS(4);PRESS(4);PRESS(4);PRESS(13);
    PRESS(5); /* Wi-Fi status -> Wi-Fi Details. */
    assert(pf_test_guard_flag()==PF_SLEEP_FLAG_CLEAR);
    TICK(1000);
    PRESS(15);assert(!pf_test_session_active()&&!pf_test_async_calls());
    pf_test_async_rssi(45);pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    assert(pf_test_status_valid()&&pf_test_walk_rssi()==45&&pf_test_async_calls()==1);

    /* A real lab admission does not inject a verified lifecycle provider. */
    pf_test_async_rssi(50);pf_test_async_prepare(0);PRESS(15);ENTERED();
    assert(pf_test_auto_pending()&&pf_test_status_valid()&&pf_test_walk_rssi()==45);
    assert(pf_test_walk_ui()==PF_STATUS_UI_LIVE&&pf_test_walk_age()==0);DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_rssi()==50&&pf_test_async_calls()==2);
    for(uint64_t ms=2000;ms<=5000;ms+=1000){TICK(ms);assert(pf_test_async_calls()==2);}
    TICK(5999);assert(pf_test_async_calls()==2);
    pf_test_async_rssi(78);pf_test_async_prepare(0);TICK(6000);ENTERED();
    assert(pf_test_auto_pending()&&pf_test_status_valid()&&pf_test_walk_rssi()==50);
    assert(pf_test_walk_ui()==PF_STATUS_UI_LIVE&&pf_test_walk_age()==5);DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_rssi()==78&&pf_test_async_calls()==3);
    /* Native Y stops; no further samples without a new successful A. */
    PRESS(15);assert(!pf_test_session_active());TICK(7000);
    assert(pf_test_async_calls()==3&&!pf_test_status_valid());
    PRESS(15);assert(!pf_test_session_active()&&pf_test_async_calls()==3);

    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();
    assert(pf_test_session_active()&&pf_test_auto_pending());
#define WAIT_FLAG(flag) do {for(unsigned i=0;i<5000&&pf_test_guard_flag()!=(flag);i++)nanosleep(&delay,0);assert(pf_test_guard_flag()==(flag));} while(0)
    *sleep_word=2;WAIT_FLAG(PF_SLEEP_FLAG_SET);assert(pf_test_guard_latched());
    *sleep_word=0;WAIT_FLAG(PF_SLEEP_FLAG_CLEAR);assert(pf_test_guard_latched());
    DRAIN();assert(!pf_test_session_active()&&!pf_test_status_valid());
    TICK(8000);assert(pf_test_async_calls()==5);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(4);PRESS(15);ENTERED();DRAIN();
    assert(!pf_test_session_active()&&!pf_test_status_valid()&&pf_test_async_calls()==7);
    assert(pf_test_walk_ui()==PF_STATUS_UI_MANUAL_FAILED&&pf_test_walk_net_result()==PF_NET_IO_ERROR);
    TICK(9000);assert(pf_test_async_calls()==7);

    /* A gap, missing clock and leaving the page must stop, not rearm. */
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    TICK(11001);assert(!pf_test_session_active()&&pf_test_async_calls()==9);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    pf_test_walk_clock(0,11002);retro_run();
    assert(!pf_test_session_active()&&pf_test_async_calls()==11);
    TICK(12000);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();
    PRESS(14);DRAIN();assert(!pf_test_session_active()&&!pf_test_status_valid()&&pf_test_async_calls()==13);
    /* A single A handles the observed two PREPARED outcomes; a third
     * consecutive PREPARED exhausts the budget and remains non-telemetry. */
    PRESS(5);TICK(13000);
    int manual_before=pf_test_async_calls();
    pf_test_async_prepare(3);PRESS(13);ENTERED();DRAIN();
    assert(!pf_test_status_valid()&&pf_test_walk_net_result()==PF_NET_PREPARED);
    assert(pf_test_async_calls()==manual_before+3);
    pf_test_async_rssi(60);pf_test_async_prepare(0);pf_test_async_prepared_count(2);
    PRESS(13);ENTERED();DRAIN();
    assert(pf_test_status_valid()&&pf_test_walk_rssi()==60&&pf_test_async_calls()==manual_before+6);
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid());
    int before=pf_test_async_calls();
#ifdef PF_R2_CONTINUOUS_POLL
    /* Confirmed preparation is followed by a separate short recheck, never
     * an extra send within the dirty operation. Normal samples remain 5 s. */
    for(uint64_t ms=14000;ms<18000;ms+=1000)TICK(ms);
    pf_test_async_prepare(3);TICK(18000);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_age()==5);
    assert(pf_test_async_calls()==before+1);
    TICK(18249);assert(pf_test_async_calls()==before+1);
    pf_test_async_prepare(3);TICK(18250);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid());
    TICK(18499);assert(pf_test_async_calls()==before+2);
    pf_test_async_rssi(72);pf_test_async_prepare(0);TICK(18500);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_rssi()==72&&pf_test_walk_age()==0);
    for(uint64_t ms=19500;ms<23500;ms+=1000)TICK(ms);
    TICK(23499);assert(pf_test_async_calls()==before+3);
    /* A success reset the two-retry budget; a third PREPARED stops. */
    pf_test_async_prepare(3);TICK(23500);ENTERED();DRAIN();
    assert(pf_test_session_active());
    pf_test_async_prepare(3);TICK(23750);ENTERED();DRAIN();
    assert(pf_test_session_active());
    pf_test_async_prepare(3);TICK(24000);ENTERED();DRAIN();
    assert(!pf_test_session_active()&&!pf_test_status_valid()&&pf_test_walk_ui()==PF_STATUS_UI_MANUAL_FAILED);
    assert(pf_test_walk_net_result()==PF_NET_PREP_RETRY_LIMIT);
    before=pf_test_async_calls();TICK(25000);assert(pf_test_async_calls()==before);
    /* Low-level drain cap is a separate terminal outcome, not retryable. */
    TICK(26000);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(5);PRESS(15);ENTERED();DRAIN();
    assert(!pf_test_session_active()&&!pf_test_status_valid());
    assert(pf_test_walk_ui()==PF_STATUS_UI_MANUAL_FAILED&&pf_test_walk_net_result()==PF_NET_PREP_LIMIT);
    before=pf_test_async_calls();TICK(27000);assert(pf_test_async_calls()==before);
    /* Y during a recovery delay stops without submitting another request. */
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(3);PRESS(15);ENTERED();DRAIN();
    assert(pf_test_session_active());
    before=pf_test_async_calls();PRESS(15);
    TICK(27250);assert(!pf_test_session_active()&&pf_test_async_calls()==before);
#else
    /* A confirmed drain is retried at normal cadence. No freshness reset. */
    for(uint64_t ms=14000;ms<18000;ms+=1000)TICK(ms);
    pf_test_async_prepare(3);TICK(18000);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_age()==5);
    assert(pf_test_async_calls()==before+1);
    for(uint64_t ms=19000;ms<23000;ms+=1000)TICK(ms);
    assert(pf_test_async_calls()==before+1);
    pf_test_async_rssi(72);pf_test_async_prepare(0);TICK(23000);ENTERED();DRAIN();
    assert(pf_test_session_active()&&pf_test_status_valid()&&pf_test_walk_rssi()==72&&pf_test_walk_age()==0);
    /* Three consecutive PREPARED results exhaust the two-retry budget. */
    for(uint64_t ms=24000;ms<=38000;ms+=1000){
        if(ms==28000||ms==33000||ms==38000){pf_test_async_prepare(3);TICK(ms);ENTERED();DRAIN();}
        else TICK(ms);
        if(ms==33000)assert(pf_test_session_active());
    }
    assert(!pf_test_session_active()&&!pf_test_status_valid()&&pf_test_walk_ui()==PF_STATUS_UI_MANUAL_FAILED);
    assert(pf_test_walk_net_result()==PF_NET_PREP_LIMIT);
    before=pf_test_async_calls();TICK(39000);assert(pf_test_async_calls()==before);
#endif

#ifdef PF_R2_CONTINUOUS_POLL
    /* Reuse the full guarded RSSI regression above, then prove that a
     * session crosses the old expiry with actual scheduled samples. */
    TICK(40000);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    const uint64_t start=40000;
    for(uint64_t dt=1000;dt<=PF_WALK_SESSION_LIMIT_MS+60000;dt+=1000){
        if(dt%5000==0){
            pf_test_async_prepare(0);TICK(start+dt);ENTERED();DRAIN();
        }else TICK(start+dt);
        assert(pf_test_session_active()&&pf_test_status_valid());
        assert(pf_test_walk_ui()==PF_STATUS_UI_LIVE);
    }
    for(uint64_t dt=361000;dt<365000;dt+=1000)TICK(start+dt);
    pf_test_async_prepare(0);TICK(start+365000);ENTERED();
    assert(pf_test_auto_pending()&&pf_test_session_active());
    before=pf_test_async_calls();PRESS(15);DRAIN();
    assert(!pf_test_session_active()&&!pf_test_status_valid());
    TICK(start+366000);assert(pf_test_async_calls()==before);
    puts("PASS continuous variant: six minutes of scheduled RSSI reads and explicit Y stop with pending drain");
#else
    /* Five-minute supervised session: cross the old one-minute limit with
     * successful samples and no button inputs, then expire cleanly in flight. */
    TICK(40000);
    pf_test_async_prepare(0);PRESS(13);ENTERED();DRAIN();
    pf_test_async_prepare(0);PRESS(15);ENTERED();DRAIN();
    const uint64_t start=40000;
    for(uint64_t dt=1000;dt<PF_WALK_SESSION_LIMIT_MS;dt+=1000){
        if(dt%5000==0){
            pf_test_async_prepare(0);TICK(start+dt);ENTERED();
            if(dt!=PF_WALK_SESSION_LIMIT_MS-5000)DRAIN();
        }else TICK(start+dt);
        assert(pf_test_session_active());
        if(dt==60000)assert(pf_test_status_valid()&&pf_test_walk_ui()==PF_STATUS_UI_LIVE);
    }
    before=pf_test_async_calls();
    assert(pf_test_auto_pending());
    TICK(start+PF_WALK_SESSION_LIMIT_MS);
    assert(!pf_test_session_active()&&!pf_test_status_valid());
    assert(pf_test_walk_ui()==PF_STATUS_UI_MANUAL_DRAINING);
    DRAIN();
    assert(pf_test_walk_ui()==PF_STATUS_UI_SESSION_ENDED&&!pf_test_status_valid());
    TICK(start+PF_WALK_SESSION_LIMIT_MS+1000);
    assert(pf_test_walk_ui()==PF_STATUS_UI_SESSION_ENDED&&pf_test_async_calls()==before);
#endif
    retro_unload_game();assert(pf_test_guard_flag()==PF_SLEEP_UNKNOWN);
    retro_deinit();assert(!dlclose(h));
#ifndef PF_R2_CONTINUOUS_POLL
    puts("PASS supervised walk-test: RSSI, cadence, stop, sleep, hard failure, gap, clock, navigation, bounded PREPARED recovery and five-minute expiry");
#endif
    return 0;
}
