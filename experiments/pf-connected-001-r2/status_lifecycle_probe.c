/* Test-only shared object. Libretro-shaped lifecycle subset, not a playable core.
 * No USB, network, files, real frontend hooks or device data. */
#include "retro.h"
#include "status_worker.h"
#define API __attribute__((visibility("default")))
static pf_status_worker worker;
static pf_status_poll policy;
static retro_video_refresh_t video;
static unsigned initialized,loaded;
static uint64_t now;
static uint16_t pixel;

static int sample(void *context,pf_poll_view view,pf_status_sample *out){
    (void)context;
    if(view!=PF_POLL_DETAILS)return 0;
    *out=(pf_status_sample){
        .net={PF_CONN_UP,PF_CONN_UP,PF_CONN_UP},
        .wifi={.ip=0xc0000202u,.mask=0xffffff00u,.rssi=60,.auth=1}
    };
    return 1;
}
static void close_session(void){
    loaded=0;
    pf_status_worker_destroy(&worker);
    pf_status_poll_init(&policy);
    now=0;pixel=0;
}
static bool open_session(void){
    if(!initialized||!video)return false;
    if(!pf_status_worker_init(&worker,sample,0))return false;
    loaded=1;
    return true;
}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_init(void){close_session();initialized=1;}
API void retro_deinit(void){close_session();initialized=0;video=0;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();
    return g&&open_session();
}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){
    unsigned was_loaded=loaded;
    close_session();
    if(was_loaded)(void)open_session();
}
API void retro_run(void){
    if(!loaded||!video)return;
    /* Synthetic clock and always-awake fixture; never a hardware awake claim. */
    now+=100;
    pf_status_poll_context(&policy,PF_POLL_DETAILS,1,1,1,now);
    pf_status_work_result r;
    if(pf_status_worker_take(&worker,&r))
        (void)pf_status_poll_complete(&policy,r.ticket,r.outcome==PF_STATUS_WORK_OK,now);
    uint64_t ticket=pf_status_poll_request(&policy,0);
    if(ticket&&!pf_status_worker_submit(&worker,PF_POLL_DETAILS,ticket))
        (void)pf_status_poll_complete(&policy,ticket,0,now);
    pixel=pf_status_poll_fresh(&policy)?1:0;
    video(&pixel,1,1,sizeof pixel);
}
