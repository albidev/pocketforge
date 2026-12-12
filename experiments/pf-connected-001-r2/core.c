#include "retro.h"
#include "input_ipc.h"
#include "controls.h"
#include "pf_launcher.h"
#include "usb_discovery.h"
#include <string.h>
#ifdef PF_R2_SUPERVISOR_FIXTURE
#if !defined(PF_LAUNCHER_TEST) || defined(PF_R2_MANUAL_ASYNC) || defined(PF_R2_TIMING_DIAG)
#error "Supervisor fixture is test-only and cannot share a hardware backend"
#endif
#include "supervisor_fixture_client.h"
#include "status_session.h"
#endif
#if defined(PF_R2_AUTO_SESSION) && !defined(PF_R2_AUTO_STATUS)
#error "Auto session requires automatic controller integration"
#endif
#if defined(PF_R2_AUTO_STATUS) && !defined(PF_R2_MANUAL_ASYNC)
#error "Automatic candidate requires the manual asynchronous baseline"
#endif
#ifdef PF_R2_WALK_TEST
#if !defined(PF_R2_SLEEP_GUARD) || !defined(PF_R2_AUTO_SESSION) || defined(PF_R2_LIFECYCLE_INPUTS)
#error "Walk-test candidate requires the guarded manual worker and explicit session"
#endif
#include "monotonic_clock.h"
#endif
#ifdef PF_R2_LIFECYCLE_INPUTS
#ifndef PF_R2_SLEEP_GUARD
#error "Lifecycle inputs require the sleep guard candidate"
#endif
#include "status_inputs.h"
#endif
#ifdef PF_R2_SLEEP_GUARD
#ifndef PF_R2_AUTO_SESSION
#error "Sleep guard requires the bounded auto session candidate"
#endif
#include "sleep_guard.h"
#endif
#ifdef PF_R2_AUTO_STATUS
#include "status_controller.h"
#include "status_lifecycle.h"
#ifdef PF_R2_AUTO_SESSION
#include "status_session.h"
#endif
#endif
#ifdef PF_R2_MANUAL_ASYNC
#include "status_source.h"
#ifdef PF_R2_TIMING_DIAG
#error "Use separate timing and asynchronous variants"
#endif
#endif
#ifdef PF_R2_TIMING_DIAG
#include <sys/time.h>
#include "status_timing.h"
#endif
#ifdef PF_LAUNCHER_TEST
#include <stdlib.h>
#endif
#define API __attribute__((visibility("default")))
#define W 640u
#define H 480u
_Static_assert(PF_UP==0 && PF_DOWN==1 && PF_LEFT==2 && PF_RIGHT==3 &&
               PF_ACCEPT==4 && PF_BACK==5 && PF_SEARCH==6 &&
               PF_PAGE_PREV==7 && PF_PAGE_NEXT==8 && PF_ACTION_COUNT==9,
               "SDK action order changed");
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_input_state_t input;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t sample;
static uint32_t pixels[W*H];
static uint16_t frame[W*H];
static int16_t silence[1600];
static pf_launcher launcher;
static pf_connected_menu connected;
static pf_catalog catalog;
#define MATCH_CAP 16384u
static uint32_t matches[MATCH_CAP];
#ifndef PF_LAUNCHER_TEST
static char catalog_path[1024];
#endif
static bool catalog_ready;
static void open_catalog(const struct retro_game_info *g) {
    const char *path = NULL;
#ifdef PF_LAUNCHER_TEST
    (void)g;
    path=getenv("PF_LAUNCHER_TEST_CATALOG");
#else
    const char suffix[]="/FC/PocketForge.nes";
    const char tail[]="/cubegm/cores/pocketforge.pfc";
    if(g && g->path && g->path[0]=='/') {
        size_t n=strlen(g->path), k=sizeof suffix-1;
        if(n>k && !strcmp(g->path+n-k,suffix) && n-k+sizeof tail<=sizeof catalog_path) {
            memcpy(catalog_path,g->path,n-k);
            memcpy(catalog_path+n-k,tail,sizeof tail);
            path=catalog_path;
        }
    }
    if(!path)path="/mnt/sdcard/cubegm/cores/pocketforge.pfc";
#endif
    catalog_ready=path && pf_catalog_open(&catalog,path);
    if(catalog_ready && catalog.count>MATCH_CAP){pf_catalog_close(&catalog);catalog_ready=false;}
}
static pf_surface surface={pixels,W,H,W};
static struct pf_input_ipc ipc;
static struct pf_nav nav;
static bool loaded,attached,dirty;
static enum retro_pixel_format format;
#ifdef PF_R2_TIMING_DIAG
static pf_status_timing timing;
static unsigned timing_page(void){
    return launcher.connected_menu&&launcher.selected==PF_MODE_CONNECTED&&launcher.opened&&
        connected.page>=7&&connected.page<=9?connected.page:0;
}
static pf_timing_stamp timing_stamp(void){
    struct timeval t={0};
    if(gettimeofday(&t,0)!=0)return (pf_timing_stamp){0};
    return (pf_timing_stamp){1,(int64_t)t.tv_sec,(int32_t)t.tv_usec};
}
#endif
#ifdef PF_R2_MANUAL_ASYNC
/* Owner-thread only; no scheduler or automatic reads. The worker owns the
 * local status operation until take() returns a terminal result. */
static pf_status_worker async_worker;
static bool async_pending,async_cancelled;
static uint64_t async_ticket;
static pf_poll_view async_view;
#ifdef PF_R2_AUTO_STATUS
static pf_status_controller auto_controller;
static bool auto_engaged,auto_init_attempted;
static pf_poll_view auto_init_view;
#ifdef PF_R2_AUTO_SESSION
static pf_status_session auto_session;
#ifdef PF_R2_SLEEP_GUARD
static pf_sleep_guard sleep_guard;
static pf_sleep_guard_sample sleep_sample;
static bool sleep_veto;
#ifdef PF_R2_WALK_TEST
static uint64_t walk_manual_sample_ms;
static bool walk_manual_sample_valid;
static unsigned walk_manual_prepared_retries;
static uint64_t walk_manual_attempt_ms;
static bool walk_manual_attempt_clock_ok;
static pf_poll_view walk_expired_view;
#ifdef PF_LAUNCHER_TEST
static uint64_t walk_test_now;
static int walk_test_clock_ok;
API void pf_test_walk_clock(int ok,uint64_t now){walk_test_now=now;walk_test_clock_ok=ok;}
static int walk_clock(uint64_t *now){*now=walk_test_now;return walk_test_clock_ok;}
#else
static int walk_clock(uint64_t *now){return pf_monotonic_ms(now);}
#endif
#endif
#ifdef PF_R2_LIFECYCLE_INPUTS
static pf_status_inputs lifecycle_inputs;
#endif
#endif
#endif
#endif
static pf_poll_view async_page(void){
    if(!launcher.connected_menu||launcher.selected!=PF_MODE_CONNECTED||!launcher.opened)return PF_POLL_NONE;
    switch(connected.page){
        case 7:return PF_POLL_WIFI;
        case 8:return PF_POLL_TAILNET;
        case 9:return PF_POLL_DETAILS;
        default:return PF_POLL_NONE;
    }
}
static void async_stop(void){
    pf_status_worker_destroy(&async_worker);
    async_pending=false;async_cancelled=false;async_ticket=0;async_view=PF_POLL_NONE;
#ifdef PF_R2_WALK_TEST
    walk_manual_sample_valid=false;walk_expired_view=PF_POLL_NONE;
#endif
#ifdef PF_R2_AUTO_STATUS
    pf_status_controller_init(&auto_controller);auto_engaged=false;
    auto_init_attempted=false;auto_init_view=PF_POLL_NONE;
#ifdef PF_R2_AUTO_SESSION
    auto_session=(pf_status_session){0};
#ifdef PF_R2_LIFECYCLE_INPUTS
    lifecycle_inputs=(pf_status_inputs){0};
#endif
#endif
#endif
}
static void async_begin(pf_poll_view view){
#ifdef PF_R2_WALK_TEST
    walk_manual_sample_valid=false;
    walk_manual_prepared_retries=0;
    walk_manual_attempt_clock_ok=walk_clock(&walk_manual_attempt_ms)!=0;
#endif
    connected.usb_refresh_requested=0;
    connected.usb=(pf_usb_snapshot){0};
    connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_FAILED,0};
    dirty=true;
    if(async_pending||view==PF_POLL_NONE)return;
    if(!async_worker.initialized&&!pf_status_worker_init(&async_worker,pf_status_local_source,0))return;
    if(async_ticket==UINT64_MAX||!pf_status_worker_submit(&async_worker,view,++async_ticket))return;
    async_view=view;async_pending=true;async_cancelled=false;
    connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_READING,0};
}
static void async_cancel(void){
    if(!async_pending||async_cancelled)return;
    pf_status_worker_cancel(&async_worker);
    async_cancelled=true;
    connected.usb=(pf_usb_snapshot){0};
    connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_DRAINING,0};
    dirty=true;
}
static void async_take(void){
    pf_status_work_result r;
    if(!async_pending||!pf_status_worker_take(&async_worker,&r))return;
    async_pending=false;
#ifdef PF_R2_WALK_TEST
    /* Each retry follows a terminal PREPARED with confirmed release/close.
     * Keep the same explicit A operation, same view and one worker slot;
     * never retry an error, a cancelled read, or after loss of eligibility. */
    if(!async_cancelled&&r.ticket==async_ticket&&r.view==async_view&&
       async_page()==async_view&&r.outcome==PF_STATUS_WORK_PREPARED&&
       walk_manual_prepared_retries<PF_WALK_PREPARED_RETRIES&&
       attached&&!sleep_veto&&sleep_sample.flag==PF_SLEEP_FLAG_CLEAR&&
       walk_manual_attempt_clock_ok&&async_ticket!=UINT64_MAX){
        uint64_t now;
        if(walk_clock(&now)&&now>=walk_manual_attempt_ms&&
           now-walk_manual_attempt_ms<=PF_SESSION_GAP_MS&&
           pf_status_worker_submit(&async_worker,async_view,++async_ticket)){
            ++walk_manual_prepared_retries;
            walk_manual_attempt_ms=now;async_pending=true;
            return;
        }
    }
#endif
    if(async_page()==async_view){
        connected.usb=(pf_usb_snapshot){0};
        connected.status_ui=(pf_status_ui){0};
        if(!async_cancelled){
            if(r.ticket==async_ticket&&r.view==async_view&&r.outcome==PF_STATUS_WORK_OK){
                connected.usb.net_result=PF_NET_VALID;
                connected.usb.net=r.sample.net;
                connected.usb.wifi_detail=r.sample.wifi;
                /* No inventory fields in the typed worker result. */
                connected.usb.candidate=PF_USB_UNKNOWN;
#ifdef PF_R2_WALK_TEST
                walk_manual_sample_valid=walk_clock(&walk_manual_sample_ms)!=0;
#endif
            }else {
                connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_FAILED,0};
#ifdef PF_R2_WALK_TEST
                if(r.ticket==async_ticket&&r.view==async_view){
                    if(r.outcome==PF_STATUS_WORK_PREPARED)connected.usb.net_result=PF_NET_PREPARED;
                    else if(r.outcome==PF_STATUS_WORK_FAILED)connected.usb.net_result=r.error;
                }
#endif
            }
        }
        dirty=true;
    }
    async_cancelled=false;async_view=PF_POLL_NONE;
}
#ifdef PF_R2_AUTO_STATUS
/* The auto controller and existing manual path share exactly one worker.
 * Ownership cannot transfer before the terminal result has been consumed. */
static bool auto_step(int action){
#ifndef PF_R2_AUTO_SESSION
    (void)action;
#endif
    if(async_pending)return true;
    pf_poll_view view=async_page();
#ifdef PF_R2_WALK_TEST
    /* Scoped physical lab admission, NOT the verified production provider.
     * Each actual read still goes through the unchanged typed USB source,
     * including unique metadata, live descriptor and successful cleanup checks. */
    pf_status_lifecycle sig={0};
    int clock_ok=walk_clock(&sig.now_ms);
    int awake=clock_ok&&attached&&!sleep_veto&&sleep_sample.flag==PF_SLEEP_FLAG_CLEAR;
    /* This argument is permission to attempt a fixed lab read, not independent
     * board identity/presence evidence. The worker validates each operation. */
    int board_present=1;
    int gate=awake;
#else
#ifdef PF_R2_LIFECYCLE_INPUTS
#ifdef PF_LAUNCHER_TEST
    pf_status_metadata_source metadata=0; /* Never inspect real host USB in tests. */
#else
    pf_status_metadata_source metadata=pf_status_metadata_stock;
#endif
    pf_status_lifecycle sig=pf_status_inputs_observe(&lifecycle_inputs,
        view!=PF_POLL_NONE&&!sleep_veto,action==PF_SEARCH&&attached,auto_session.active,metadata,0);
#else
    pf_status_lifecycle sig=pf_status_lifecycle_observe();
#endif
#ifdef PF_R2_SLEEP_GUARD
    /* Negative veto only: never elevate an unverified stock provider. */
    if(sleep_veto||sleep_sample.flag!=PF_SLEEP_FLAG_CLEAR)sig.verified=0;
#endif
    int gate=sig.verified==1&&(sig.awake==0||sig.awake==1)&&
        (sig.board_present==0||sig.board_present==1);
    int awake=sig.awake,board_present=sig.board_present;
#endif
    bool was_pending=auto_controller.policy.pending!=0;
#ifdef PF_R2_AUTO_SESSION
    /* Y is only available on the verified native input mapping. A remains
     * the manual refresh action; a denied toggle cannot start any I/O. */
    bool was_active=auto_session.active!=0;
    bool failed=was_active&&!was_pending&&(auto_controller.policy.paused||!async_worker.initialized);
#ifdef PF_R2_WALK_TEST
    /* Y is opt-in only after a successful manual A sample on this view.
     * Leaving the view, sleep, unknown flag, error or gap disarms the session. */
    bool admitted=gate&&(was_active||
        (connected.status_ui.phase==PF_STATUS_UI_MANUAL&&connected.usb.net_result==PF_NET_VALID));
    /* A clean session expiry is not a failed transport read. Keep its reason
     * across any pending drain, without keeping any telemetry alive. */
    if(walk_expired_view!=view||!awake||action==PF_ACCEPT||action==PF_SEARCH)
        walk_expired_view=PF_POLL_NONE;
    if(was_active&&admitted&&!failed&&action!=PF_SEARCH&&action!=PF_ACCEPT&&
       view==auto_session.view&&sig.now_ms>=auto_session.last_ms&&
       sig.now_ms-auto_session.last_ms<=PF_SESSION_GAP_MS&&
       sig.now_ms>=auto_session.started_ms&&sig.now_ms-auto_session.started_ms>=PF_SESSION_LIMIT_MS)
        walk_expired_view=view;
    bool managed=pf_status_session_step_admitted(&auto_session,view,admitted,sig.now_ms,
                                                  action==PF_SEARCH,was_pending,failed);
    unsigned mode=managed?2u:(!was_pending&&!was_active&&admitted&&view!=PF_POLL_NONE?1u:0u);
#else
    sig.verified=gate&&attached;
    bool managed=pf_status_session_step(&auto_session,view,sig,action==PF_SEARCH,was_pending,failed);
    unsigned mode=managed?2u:(!was_pending&&sig.verified==1&&sig.awake==1&&sig.board_present==1&&view!=PF_POLL_NONE?1u:0u);
#endif
    bool started=managed&&!was_active;
    gate=managed;
    if(connected.status_session_mode!=mode){connected.status_session_mode=mode;dirty=true;}
#else
    bool managed=gate&&view!=PF_POLL_NONE;
#endif
    if(!managed||auto_init_view!=view){auto_init_attempted=false;auto_init_view=view;}
    if(!managed&&!auto_engaged&&!was_pending)return false;
    int manual=managed&&connected.usb_refresh_requested;
#ifdef PF_R2_AUTO_SESSION
    manual=managed&&!was_pending&&(manual||started);
#endif
    if(managed&&awake&&board_present&&!async_worker.initialized&&
       (!auto_init_attempted||manual)){
        auto_init_attempted=true;
        (void)pf_status_worker_init(&async_worker,pf_status_local_source,0);
    }
    if(managed||was_pending)connected.usb_refresh_requested=0;
    pf_status_ui previous_ui=connected.status_ui;
    pf_usb_snapshot previous_usb=connected.usb;
#ifdef PF_R2_WALK_TEST
    pf_net_result failure_reason=auto_controller.error;
    /* On the initial Y refresh, retain the successful manual sample too,
     * but only with its original timestamp, on the same eligible view. */
    if(started&&async_worker.initialized&&walk_manual_sample_valid&&
       previous_usb.net_result==PF_NET_VALID&&sig.now_ms>=walk_manual_sample_ms&&
       sig.now_ms-walk_manual_sample_ms<PF_POLL_STALE_MS){
        pf_status_poll *p=&auto_controller.policy;
        pf_status_poll_context(p,view,awake,board_present,1,sig.now_ms);
        if(p->eligible&&!p->pending){
            auto_controller.cached=(pf_status_sample){previous_usb.net,previous_usb.wifi_detail};
            p->sample_time=walk_manual_sample_ms;p->valid=1;p->paused=0;
        }
    }
    if(started)walk_manual_sample_valid=false;
#endif
    pf_status_controller_step(&auto_controller,&async_worker,view,gate,
                              awake,board_present,manual,sig.now_ms);
    (void)pf_status_controller_apply(&auto_controller,&connected);
    if(!managed&&auto_controller.policy.pending&&view!=PF_POLL_NONE){
        connected.usb=(pf_usb_snapshot){0};
        connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_DRAINING,0};
    }

#ifdef PF_R2_AUTO_SESSION
    if(failed&&!managed&&view!=PF_POLL_NONE){
        connected.usb=(pf_usb_snapshot){0};
#ifdef PF_R2_WALK_TEST
        connected.usb.net_result=failure_reason;
#endif
        connected.status_ui=(pf_status_ui){PF_STATUS_UI_MANUAL_FAILED,0};
    }
#ifdef PF_R2_WALK_TEST
    if(!managed&&!auto_controller.policy.pending&&walk_expired_view==view&&view!=PF_POLL_NONE){
        connected.usb=(pf_usb_snapshot){0};
        connected.status_ui=(pf_status_ui){PF_STATUS_UI_SESSION_ENDED,0};
        walk_expired_view=PF_POLL_NONE;
    }
#endif
#endif
    if(memcmp(&previous_ui,&connected.status_ui,sizeof previous_ui)||
       memcmp(&previous_usb,&connected.usb,sizeof previous_usb))dirty=true;
    auto_engaged=managed;
    return managed||was_pending||auto_controller.policy.pending;
}
#ifdef PF_LAUNCHER_TEST
API int pf_test_auto_pending(void){return auto_controller.policy.pending!=0;}
#ifdef PF_R2_AUTO_SESSION
API int pf_test_session_active(void){return auto_session.active;}
API int pf_test_manual_pending(void){return async_pending;}
#ifdef PF_R2_SLEEP_GUARD
API int pf_test_guard_flag(void){return sleep_guard.running?pf_sleep_guard_observe(&sleep_guard,false).flag:PF_SLEEP_UNKNOWN;}
API int pf_test_guard_latched(void){return sleep_guard.running?pf_sleep_guard_observe(&sleep_guard,false).interrupted:0;}
API int pf_test_status_valid(void){return connected.usb.net_result==PF_NET_VALID;}
#ifdef PF_R2_WALK_TEST
API unsigned pf_test_walk_rssi(void){return connected.usb.wifi_detail.rssi;}
API unsigned pf_test_walk_ui(void){return connected.status_ui.phase;}
API unsigned pf_test_walk_age(void){return connected.status_ui.sample_age_s;}
API unsigned pf_test_walk_net_result(void){return connected.usb.net_result;}
#endif
#endif
#endif
#endif
#endif
#endif
#ifdef PF_R2_SUPERVISOR_FIXTURE
/* Test-only composition: no real USB backend is linked. The harness owns
 * the trusted synthetic lifecycle and supplies an already-connected fd. */
static pf_fixture_client fixture_client;
static pf_status_session fixture_session;
static pf_status_poll fixture_policy;
static pf_status_lifecycle fixture_sig;
static pf_status_sample fixture_cached;
static bool fixture_clock_ok,fixture_pending_auto;
static pf_poll_view fixture_view,fixture_pending_view;
static pf_poll_view fixture_page(void){
    if(launcher.connected_menu!=&connected||launcher.selected!=PF_MODE_CONNECTED||!launcher.opened)return PF_POLL_NONE;
    return connected.page==7?PF_POLL_WIFI:connected.page==8?PF_POLL_TAILNET:connected.page==9?PF_POLL_DETAILS:PF_POLL_NONE;
}
static bool fixture_eligible(void){
    return fixture_clock_ok&&fixture_sig.verified==1&&fixture_sig.awake==1&&fixture_sig.board_present==1;
}
static void fixture_clear(pf_status_ui_phase phase){
    connected.usb=(pf_usb_snapshot){0};connected.status_ui=(pf_status_ui){phase,0};
    connected.status_session_mode=0;dirty=true;
}
static void fixture_close(void){
    pf_fixture_client_close(&fixture_client);
    fixture_session=(pf_status_session){0};pf_status_poll_init(&fixture_policy);
    fixture_cached=(pf_status_sample){0};fixture_view=fixture_pending_view=PF_POLL_NONE;
    fixture_pending_auto=false;
}
static void fixture_abort(pf_status_ui_phase phase){
    fixture_close();fixture_clear(phase);
}
static void fixture_publish(pf_status_sample s){
    connected.usb=(pf_usb_snapshot){.net_result=PF_NET_VALID,.candidate=PF_USB_UNKNOWN,.net=s.net,.wifi_detail=s.wifi};
    dirty=true;
}
static void fixture_step(int action){
    pf_poll_view view=fixture_page();
    bool requested=connected.usb_refresh_requested!=0;
    connected.usb_refresh_requested=0;
    if(fixture_client.phase==PF_FC_CLOSED){
        if(requested&&view!=PF_POLL_NONE)fixture_clear(PF_STATUS_UI_MANUAL_FAILED);
        return;
    }
    if(!fixture_eligible()||view!=fixture_view){
        fixture_abort(PF_STATUS_UI_MANUAL);return;
    }
    uint64_t now=fixture_sig.now_ms;
    bool pending=fixture_pending_view!=PF_POLL_NONE;
    bool ready=fixture_client.phase==PF_FC_READY;
    bool was_active=fixture_session.active!=0;
    pf_status_lifecycle sig=fixture_sig;
    if(!attached)sig.verified=0;
    bool active=pf_status_session_step(&fixture_session,view,sig,
        attached&&action==PF_SEARCH,pending||!ready,false);
    if(was_active&&!active){
        fixture_abort(PF_STATUS_UI_MANUAL);return;
    }
    pf_status_poll_context(&fixture_policy,view,active,1,1,now);
    bool start=false;
    if(!pending&&ready){
        if(active)start=pf_status_poll_request(&fixture_policy,!was_active||requested)!=0;
        else start=requested;
    }
    if(start){
        if(!pf_fixture_client_begin(&fixture_client,view,now)){
            fixture_abort(PF_STATUS_UI_MANUAL_FAILED);return;
        }
        fixture_pending_view=view;fixture_pending_auto=active;
        fixture_clear(active?PF_STATUS_UI_REFRESHING:PF_STATUS_UI_MANUAL_READING);
        pending=true;
    }else if(requested&&!pending&&!ready){
        /* An attach handshake does not queue a read. */
        fixture_clear(PF_STATUS_UI_MANUAL_FAILED);
    }
    pf_supervisor_reply result;
    pf_fixture_client_event e=pf_fixture_client_step(&fixture_client,true,fixture_clock_ok,now,&result);
    if(e==PF_FC_DISCONNECTED){
        fixture_abort(PF_STATUS_UI_MANUAL_FAILED);return;
    }
    if(e==PF_FC_RESULT||e==PF_FC_DENIED){
        if(!pending||fixture_pending_view!=view){
            fixture_abort(PF_STATUS_UI_MANUAL_FAILED);return;
        }
        bool success=e==PF_FC_RESULT&&result.outcome==PF_STATUS_WORK_OK;
        if(fixture_pending_auto){
            if(!pf_status_poll_complete(&fixture_policy,fixture_policy.ticket,success,now)||!success){
                fixture_abort(PF_STATUS_UI_MANUAL_FAILED);return;
            }
            fixture_cached=result.sample;
        }else{
            fixture_clear(success?PF_STATUS_UI_MANUAL:PF_STATUS_UI_MANUAL_FAILED);
            if(success)fixture_publish(result.sample);
        }
        fixture_pending_view=PF_POLL_NONE;fixture_pending_auto=false;
    }
    unsigned mode=active?2u:attached&&fixture_client.phase==PF_FC_READY?1u:0u;
    if(connected.status_session_mode!=mode){connected.status_session_mode=mode;dirty=true;}
    if(active){
        pf_status_ui ui={PF_STATUS_UI_WAITING,0};
        if(fixture_policy.pending)ui.phase=PF_STATUS_UI_REFRESHING;
        else if(pf_status_poll_fresh(&fixture_policy)){
            ui.phase=PF_STATUS_UI_LIVE;
            ui.sample_age_s=(unsigned)((now-fixture_policy.sample_time)/1000u);
        }else if(fixture_policy.valid)ui.phase=PF_STATUS_UI_STALE;
        if(ui.phase!=connected.status_ui.phase||ui.sample_age_s!=connected.status_ui.sample_age_s){
            connected.status_ui=ui;
            if(ui.phase==PF_STATUS_UI_LIVE)fixture_publish(fixture_cached);
            else connected.usb=(pf_usb_snapshot){0};
            dirty=true;
        }
    }
}
API void pf_test_fixture_lifecycle(int verified,int awake,int present,int clock_ok,uint64_t now){
    fixture_sig=(pf_status_lifecycle){verified,awake,present,now};fixture_clock_ok=clock_ok!=0;
}
API int pf_test_fixture_attach(int fd,uint64_t epoch){
    pf_poll_view view=fixture_page();
    if(!loaded||view==PF_POLL_NONE||!fixture_eligible()||
       !pf_fixture_client_open(&fixture_client,fd,epoch,fixture_sig.now_ms))return 0;
    fixture_view=view;fixture_clear(PF_STATUS_UI_MANUAL);return 1;
}
API int pf_test_fixture_ready(void){return fixture_client.phase==PF_FC_READY;}
API int pf_test_fixture_pending(void){return fixture_pending_view!=PF_POLL_NONE;}
API int pf_test_fixture_active(void){return fixture_session.active;}
API int pf_test_fixture_closed(void){return fixture_client.phase==PF_FC_CLOSED;}
API int pf_test_fixture_valid(void){return connected.usb.net_result==PF_NET_VALID;}
API unsigned pf_test_fixture_page(void){return connected.page;}
API unsigned pf_test_fixture_ui(void){return (unsigned)connected.status_ui.phase;}
API uint32_t pf_test_fixture_ip(void){return connected.usb.wifi_detail.ip;}
#endif
static void close_session(void){
    loaded=false; attached=false;
#ifdef PF_R2_SUPERVISOR_FIXTURE
    fixture_close();fixture_sig=(pf_status_lifecycle){0};fixture_clock_ok=false;
#endif
#ifdef PF_R2_SLEEP_GUARD
    pf_sleep_guard_stop(&sleep_guard);sleep_sample=(pf_sleep_guard_sample){0};sleep_veto=false;
#endif
#ifdef PF_R2_MANUAL_ASYNC
    async_stop();
#endif
#ifdef PF_R2_TIMING_DIAG
    timing=(pf_status_timing){0};
#endif
    launcher.connected_menu=NULL;
    memset(&connected,0,sizeof connected);
    launcher.catalog=NULL; launcher.matches=NULL; launcher.match_capacity=0;
    pf_catalog_close(&catalog); catalog_ready=false;
    (void)pf_input_detach(&ipc);
}
static void reset_launcher(void){
#ifdef PF_R2_SUPERVISOR_FIXTURE
    fixture_close();fixture_sig=(pf_status_lifecycle){0};fixture_clock_ok=false;
#endif
#ifdef PF_R2_MANUAL_ASYNC
    async_stop();
#endif
#ifdef PF_R2_TIMING_DIAG
    timing=(pf_status_timing){0};
#endif
    memset(&launcher,0,sizeof launcher);
    memset(&connected,0,sizeof connected);
#ifdef PF_LAUNCHER_TEST
    if(getenv("PF_R2_USB_ROOT"))
#endif
    {
        connected.usb_discovery_only=1;
        connected.focus=4;
        launcher.connected_menu=&connected;
    }
    nav=(struct pf_nav){0}; dirty=true;
    if(catalog_ready){launcher.catalog=&catalog;launcher.matches=matches;launcher.match_capacity=MATCH_CAP;}
    /* No emulator map, process adapter, registry or persistence. Play remains disabled. */
}
static void draw(void){
    pf_launcher_draw(&surface,&launcher);
#ifdef PF_R2_TIMING_DIAG
    if(timing_page())pf_status_timing_draw(&surface,&timing);
#endif
    for(size_t i=0;i<W*H;i++){
        uint32_t c=pixels[i];
        unsigned r=(c>>19)&31u,g=(c>>10)&63u,b=(c>>3)&31u;
        frame[i]=(uint16_t)(format==RETRO_PIXEL_FORMAT_RGB565?
                             (r<<11)|(g<<5)|b:(r<<10)|((g>>1)<<5)|b);
    }
    dirty=false;
}
API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){input=cb;}
API void retro_init(void){close_session();reset_launcher();}
API void retro_deinit(void){close_session();}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge Connected Lab","0.3.7","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    close_session();reset_launcher();
    if(!g||!video||ipc.words)return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env||!env(10,&format))format=RETRO_PIXEL_FORMAT_0RGB1555;
#ifdef PF_LAUNCHER_TEST
    const char *path=getenv("PF_LAUNCHER_TEST_PATH");
#else
    const char *path="/tmp/joy_key";
#endif
    attached=pf_input_attach(&ipc,path);
    open_catalog(g);reset_launcher();
#ifdef PF_R2_SLEEP_GUARD
#ifdef PF_LAUNCHER_TEST
    (void)pf_sleep_guard_start(&sleep_guard,getenv("PF_SLEEP_TEST_PATH"));
#else
    (void)pf_sleep_guard_start(&sleep_guard,"/tmp/cubegame_status");
#endif
#endif
    loaded=true;return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){close_session();}
API void retro_reset(void){reset_launcher();}
API void retro_run(void){
    if(!loaded||!video)return;
#ifdef PF_R2_SLEEP_GUARD
    sleep_sample=pf_sleep_guard_observe(&sleep_guard,true);
    sleep_veto=sleep_sample.interrupted||sleep_sample.flag==PF_SLEEP_FLAG_SET;
    if(sleep_veto){
        /* Consume the sleep latch before accepting a terminal result or input. */
        async_cancel();
        if(async_page()!=PF_POLL_NONE&&!async_pending){
            connected.usb=(pf_usb_snapshot){0};
            connected.status_ui=(pf_status_ui){0};
            dirty=true;
        }
        connected.usb_refresh_requested=0;
        nav=(struct pf_nav){0};
    }
#endif
    if(poll)poll();
    struct pf_input_sample s={0};
    if(attached&&!pf_input_sample(&ipc,&s)){attached=false;(void)pf_input_detach(&ipc);}
    unsigned lr=0;
    if(!attached&&input)for(unsigned i=0;i<16;i++)if(input(0,1,0,i))lr|=1u<<i;
    int a=pf_nav_step(&nav,attached,s.word0,lr);
#ifdef PF_R2_SUPERVISOR_FIXTURE
    if(fixture_pending_view!=PF_POLL_NONE&&a==PF_ACCEPT)a=PF_NAV_NONE;
#endif
    if(a!=PF_NAV_NONE){
#ifdef PF_R2_AUTO_STATUS
        /* Leaving a status page is safe: invalidate its in-flight result.
         * Do not enter another USB action while that request is draining. */
        if(auto_controller.policy.pending&&async_page()==PF_POLL_NONE&&a==PF_ACCEPT)
            a=PF_NAV_NONE;
#endif
#ifdef PF_R2_MANUAL_ASYNC
        /* While I/O is owned, retain the status screen. B cancels and drains;
         * no navigation or other USB operation may start until completion. */
        if(async_pending){
            if(a==PF_BACK)async_cancel();
            a=PF_NAV_NONE;
        }
        if(a!=PF_NAV_NONE){
#endif
#ifdef PF_R2_TIMING_DIAG
        unsigned prior=timing_page();
#endif
        pf_launcher_input(&launcher,(pf_action)a);dirty=true;
#ifdef PF_R2_TIMING_DIAG
        if(prior!=timing_page())timing=(pf_status_timing){0};
#endif
    }
#ifdef PF_R2_MANUAL_ASYNC
    }
    async_take();
#ifdef PF_R2_SLEEP_GUARD
    if(sleep_veto){connected.usb_refresh_requested=0;a=PF_NAV_NONE;}
#endif
#ifdef PF_R2_AUTO_STATUS
    bool auto_owned=auto_step(a);
    if(!auto_owned)
#endif
    if(!async_pending&&async_page()!=PF_POLL_NONE&&connected.usb_refresh_requested)
        async_begin(async_page());
#endif
#ifdef PF_R2_SUPERVISOR_FIXTURE
    fixture_step(a);
#else
    if(launcher.connected_menu&&launcher.selected==PF_MODE_CONNECTED&&launcher.opened&&
#ifdef PF_R2_MANUAL_ASYNC
       !async_pending&&
#ifdef PF_R2_AUTO_STATUS
       !auto_owned&&
#endif
       connected.page==5&&connected.usb_refresh_requested){
#else
       (connected.page==5||(connected.page>=7&&connected.page<=9))&&connected.usb_refresh_requested){
#endif
        pf_usb_snapshot (*scan)(const char*,const char*,const char*,const char*)=
            connected.page==9?pf_usb_wifi_detail:
            connected.page>=7?pf_usb_net_status:
            connected.usb_detail_page==4?pf_usb_led_test:
            connected.usb_detail_page==3?pf_usb_live_descriptor:
            connected.usb_detail_page==2?pf_usb_probe:pf_usb_discover;
#ifdef PF_R2_TIMING_DIAG
        pf_timing_stamp before=timing_page()?timing_stamp():(pf_timing_stamp){0};
#endif
#ifdef PF_LAUNCHER_TEST
        connected.usb=scan(getenv("PF_R2_USB_ROOT"),getenv("PF_R2_DEV_ROOT"),
                                      getenv("PF_R2_DRIVER_ROOT"),getenv("PF_R2_MODULE_ROOT"));
#else
        connected.usb=scan("/sys/bus/usb/devices","/dev",
                                      "/sys/bus/usb/drivers","/sys/module");
#endif
#ifdef PF_R2_TIMING_DIAG
        if(timing_page())timing=pf_status_timing_measure(before,timing_stamp(),connected.usb.usbfs_closed);
#endif
        connected.usb_refresh_requested=0;dirty=true;
    }
#endif
    if(dirty)draw();
    video(frame,W,H,W*sizeof(uint16_t));
    if(audio)(void)audio(silence,800);
    else if(sample)for(unsigned i=0;i<800;i++)sample(0,0);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
