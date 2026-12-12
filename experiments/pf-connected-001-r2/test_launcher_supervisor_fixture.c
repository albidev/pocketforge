#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "supervisor_fixture_wire.h"
#include "monotonic_clock.h"
#include <assert.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static char keypath[]="/tmp/pf-launcher-supervisor.XXXXXX";
static int id=-1;
static volatile uint32_t *words;
static unsigned frames;
static void cleanup(void){
    if(words)(void)shmdt((const void *)words);
    if(id>=0)(void)shmctl(id,IPC_RMID,0);
    (void)unlink(keypath);
}
static bool env(unsigned cmd,void *p){return cmd==10&&*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);++frames;}
static void request(int fd,pf_fixture_op op,pf_poll_view view,uint64_t ticket){
    unsigned char bytes[17];
    pf_fixture_request r;
    ssize_t n=recv(fd,bytes,sizeof bytes,MSG_DONTWAIT);
    assert(n==16&&pf_fixture_decode(bytes,(size_t)n,&r));
    assert(r.op==op&&r.view==view&&r.ticket==ticket);
}
static void reply(int fd,pf_fixture_op op,pf_fixture_code code,pf_sup_phase phase,const pf_supervisor_reply *r){
    unsigned char p[64];pf_fixture_reply(p,op,code,phase,1,1,r);
    assert(send(fd,p,sizeof p,0)==(ssize_t)sizeof p);
}
static void no_packet(int fd){
    unsigned char p[64];
    assert(recv(fd,p,sizeof p,MSG_DONTWAIT)<0&&(errno==EAGAIN||errno==EWOULDBLOCK));
}
static void closed_peer(int fd){
    unsigned char p[64];ssize_t n=recv(fd,p,sizeof p,MSG_DONTWAIT);
    assert(n==0||(n<0&&errno==ECONNRESET));
    assert(!close(fd));
}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2||argc==3);
    int fd=mkstemp(keypath);assert(fd>=0&&!close(fd)&&!atexit(cleanup));
    key_t key=ftok(keypath,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    id=shmget(key,8,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);
    void *p=shmat(id,0,0);assert(p!=(void *)-1);words=p;words[0]=words[1]=0;
    assert(!setenv("PF_LAUNCHER_TEST_PATH",keypath,1)&&!setenv("PF_R2_USB_ROOT",keypath,1));
    assert(!unsetenv("PF_LAUNCHER_TEST_CATALOG"));
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(void,retro_init,(void));GET(void,retro_deinit,(void));
    GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));
    GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));
    GET(void,retro_unload_game,(void));GET(void,retro_reset,(void));
    GET(void,pf_test_fixture_lifecycle,(int,int,int,int,uint64_t));
    GET(int,pf_test_fixture_attach,(int,uint64_t));
    GET(int,pf_test_fixture_ready,(void));GET(int,pf_test_fixture_pending,(void));
    GET(int,pf_test_fixture_active,(void));GET(int,pf_test_fixture_closed,(void));
    GET(int,pf_test_fixture_valid,(void));GET(unsigned,pf_test_fixture_page,(void));
    GET(unsigned,pf_test_fixture_ui,(void));GET(uint32_t,pf_test_fixture_ip,(void));
#define PRESS(bit) do {words[0]=UINT32_C(1)<<(bit);retro_run();words[0]=0;retro_run();} while(0)
#define TICK(t) do {pf_test_fixture_lifecycle(1,1,1,1,t);retro_run();} while(0)
#define NAV() do {PRESS(5);PRESS(6);PRESS(13);PRESS(4);PRESS(4);PRESS(4);PRESS(4);PRESS(13);assert(pf_test_fixture_page()==7);} while(0)
    retro_set_environment(env);retro_set_video_refresh(video);retro_init();
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};
    assert(retro_load_game(&g));retro_run();NAV();
    if(argc==3){
        const struct timespec delay={0,1000000};uint64_t now;
        assert(pf_monotonic_ms(&now));TICK(now);
        assert(pf_test_fixture_attach(atoi(argv[2]),1));
        for(unsigned i=0;i<1000&&!pf_test_fixture_ready();i++){
            assert(pf_monotonic_ms(&now));TICK(now);nanosleep(&delay,0);
        }
        assert(pf_test_fixture_ready());PRESS(13);
        assert(pf_test_fixture_pending());
        for(unsigned i=0;i<1800&&pf_test_fixture_pending();i++){
            assert(pf_monotonic_ms(&now));TICK(now);nanosleep(&delay,0);
        }
        assert(!pf_test_fixture_pending()&&pf_test_fixture_valid());
        retro_unload_game();assert(pf_test_fixture_closed());
        retro_deinit();assert(!dlclose(h));
        puts("PASS actual launcher through standalone synthetic supervisor");return 0;
    }
    int pair[2];uint64_t ticket=1;
    pf_supervisor_reply result={.token={1,1,1,PF_POLL_WIFI},.outcome=PF_STATUS_WORK_OK,
        .sample={.net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP}}};
#define ATTACH(t) do {TICK(t);assert(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,pair));assert(pf_test_fixture_attach(pair[0],1));retro_run();request(pair[1],PF_FIX_ATTACH,PF_POLL_NONE,0);reply(pair[1],PF_FIX_ATTACH,PF_FIX_OK,PF_SUP_IDLE,0);retro_run();assert(pf_test_fixture_ready());} while(0)
#define ACK(view,t) do {result.token.ticket=ticket;result.token.view=(view);reply(pair[1],PF_FIX_BEGIN,PF_FIX_OK,PF_SUP_BUSY,&result);TICK(t);retro_run();request(pair[1],PF_FIX_POLL,PF_POLL_NONE,ticket);} while(0)
#define COMPLETE(t) do {reply(pair[1],PF_FIX_POLL,PF_FIX_RESULT,PF_SUP_IDLE,&result);TICK(t);assert(!pf_test_fixture_pending()&&pf_test_fixture_valid());} while(0)
    PRESS(13);assert(pf_test_fixture_ui()==PF_STATUS_UI_MANUAL_FAILED&&!pf_test_fixture_valid());
    ATTACH(100);assert(!pf_test_fixture_active());no_packet(pair[1]);
    PRESS(13);assert(pf_test_fixture_pending());request(pair[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    PRESS(13);assert(pf_test_fixture_pending());no_packet(pair[1]);
    ACK(PF_POLL_WIFI,101);COMPLETE(102);
    assert(pf_test_fixture_ui()==PF_STATUS_UI_MANUAL);

    TICK(200);++ticket;PRESS(15);assert(pf_test_fixture_active()&&pf_test_fixture_pending());
    request(pair[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);ACK(PF_POLL_WIFI,201);COMPLETE(202);
    assert(pf_test_fixture_ui()==PF_STATUS_UI_LIVE);
    for(uint64_t t=1000;t<=5000;t+=1000){TICK(t);no_packet(pair[1]);}
    TICK(5201);no_packet(pair[1]);
    TICK(5202);assert(pf_test_fixture_pending());request(pair[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    ++ticket;result.token.ticket=ticket;
    reply(pair[1],PF_FIX_BEGIN,PF_FIX_OK,PF_SUP_BUSY,&result);
    pf_test_fixture_lifecycle(1,0,1,1,5203);retro_run();
    assert(pf_test_fixture_closed()&&!pf_test_fixture_active()&&!pf_test_fixture_pending()&&!pf_test_fixture_valid());
    closed_peer(pair[1]);

    ATTACH(5300);assert(!pf_test_fixture_active());no_packet(pair[1]);
    ticket=1;PRESS(13);request(pair[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    ACK(PF_POLL_WIFI,5301);PRESS(14);
    assert(pf_test_fixture_page()==0&&pf_test_fixture_closed()&&!pf_test_fixture_pending());
    closed_peer(pair[1]);
    PRESS(13);assert(pf_test_fixture_page()==7);
    ATTACH(5400);PRESS(13);request(pair[1],PF_FIX_BEGIN,PF_POLL_WIFI,0);
    TICK(7399);assert(pf_test_fixture_pending());TICK(7400);
    assert(pf_test_fixture_closed()&&!pf_test_fixture_pending()&&pf_test_fixture_ui()==PF_STATUS_UI_MANUAL_FAILED);
    closed_peer(pair[1]);

    PRESS(5);assert(pf_test_fixture_page()==9);ATTACH(7500);
    PRESS(13);request(pair[1],PF_FIX_BEGIN,PF_POLL_DETAILS,0);
    result.sample.wifi=(pf_wifi_detail){.ip=0xc0000202u,.gateway=0xc0000201u,.mask=0xffffff00u,.dns=0xc0000201u,.rssi=60,.auth=1};
    ACK(PF_POLL_DETAILS,7501);COMPLETE(7502);
    assert(pf_test_fixture_ip()==0xc0000202u);
    ++ticket;PRESS(13);request(pair[1],PF_FIX_BEGIN,PF_POLL_DETAILS,0);
    retro_unload_game();assert(pf_test_fixture_closed()&&!pf_test_fixture_pending());
    closed_peer(pair[1]);
    assert(retro_load_game(&g));retro_run();NAV();ATTACH(8000);
    retro_reset();assert(pf_test_fixture_closed()&&!pf_test_fixture_valid());
    closed_peer(pair[1]);
    retro_unload_game();retro_deinit();assert(!dlclose(h));assert(frames>50);
    puts("PASS launcher fixture: manual status, auto cadence, sleep veto, cancel, timeout, details and unload/reset");return 0;
}
