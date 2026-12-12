#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "lifecycle_trace.h"
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>
#include <unistd.h>
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);}
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565;}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);
    char path[]="/tmp/pf-lifecycle-lab-test.XXXXXX";
    int fd=mkstemp(path);assert(fd>=0&&!close(fd));
    key_t key=ftok(path,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    int id=shmget(key,4,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);
    volatile uint32_t *p=shmat(id,0,0);assert(p!=(void *)-1);*p=0;
    assert(!setenv("PF_SLEEP_TEST_PATH",path,1));
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));
    GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
    GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));GET(void,retro_unload_game,(void));
    GET(pf_lifecycle_trace,pf_test_trace_snapshot,(void));
    const struct timespec delay={0,10000000};
    retro_set_environment(env);retro_set_video_refresh(video);retro_init();
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    assert(retro_load_game(&g));retro_run();
#define WAIT(condition) do {unsigned tries=0;while(!(condition)&&tries++<500)nanosleep(&delay,0);assert(condition);} while(0)
    WAIT(pf_test_trace_snapshot().last==PF_SLEEP_FLAG_CLEAR);
    unsigned frames=pf_test_trace_snapshot().owner.samples;
    *p=2;WAIT(pf_test_trace_snapshot().sleep_seen);
    *p=0;WAIT(pf_test_trace_snapshot().wake_seen);
    pf_lifecycle_trace t=pf_test_trace_snapshot();
    assert(t.owner.samples==frames&&t.max_samples_without_owner>=2);
    retro_run();
    assert(pf_test_trace_snapshot().owner.samples>frames);
    retro_unload_game();assert(!pf_test_trace_snapshot().worker.samples);
    struct shmid_ds ds;assert(!shmctl(id,IPC_STAT,&ds)&&ds.shm_nattch==1);
    assert(retro_load_game(&g));WAIT(pf_test_trace_snapshot().last==PF_SLEEP_FLAG_CLEAR);
    assert(!pf_test_trace_snapshot().sleep_seen&&!pf_test_trace_snapshot().wake_seen);
    retro_unload_game();retro_deinit();assert(!dlclose(h));
    assert(!shmdt((const void *)p)&&!shmctl(id,IPC_RMID,0)&&!unlink(path));
    puts("PASS independent observer continues without retro_run; unload joins, detach, reload");
    return 0;
}
