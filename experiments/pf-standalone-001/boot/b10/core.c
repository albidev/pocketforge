/* Shared FC lifecycle. R2 simulates X, R3 only verifies the fixed file. */
#include "retro.h"
#include "probe.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <stdio.h>

#ifdef B10_R5
#ifndef B10_R2
#error R5 only instruments the simulated control
#endif
#include "trace.h"
void r5_begin(void);
void r5_mark(enum r5_event);
#else
#define r5_begin() ((void)0)
#define r5_mark(e) ((void)0)
#endif

#define API __attribute__((visibility("default")))
#define W PF_SCREEN_W
#define H PF_SCREEN_H
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t audio_sample;
static uint32_t pixels[W*H];
static uint16_t frame[W*H];
static int16_t silence[1600];
static pf_surface surface = {pixels, W, H, W};
static enum retro_pixel_format format;
static bool loaded, armed, dirty;
static retro_input_state_t input;
static b10_probe probe;


static void number(char buf[16], int n)
{
    if (n < 0) snprintf(buf, 16, "-");
    else snprintf(buf, 16, "%d", n);
}

static void draw(void)
{
    char parent[16];
    number(parent, probe.parent);
#if defined(B10_R2) && defined(B10_R3)
#error "select one control"
#elif defined(B10_R3)
    char runs[16], error[16];
    number(runs, (int)probe.runs);
    number(error, probe.error ? probe.error : -1);
    const char *labels[] = {"RESULT", "STOCK PID", "MODE", "RUN COUNT",
                            "ACCESS", "ERRNO", "TARGET"};
    const char *values[] = {b10_label(probe.state), parent, "NO CHILD", runs,
                            "READ ONLY", error, "PFB10.ELF"};
    const char *revision = "B10 R3", *title = "ELF FILE CHECK";
    bool complete = probe.state == B10_FILE_OK;
#elif defined(B10_R2)
    char runs[16];
    number(runs, (int)probe.runs);
    const char *labels[] = {"RESULT", "STOCK PID", "MODE", "RUN COUNT",
                            "CHILD PID", "CHILD EXIT", "TARGET"};
    const char *values[] = {b10_label(probe.state), parent, "NO CHILD", runs, "-", "-", "NONE"};
#ifdef B10_R5
    const char *revision = "B10 R5", *title = "OTG QUIT CONTROL";
#else
    const char *revision = "B10 R2", *title = "QUIT CONTROL";
#endif
    bool complete = probe.state == B10_SIMULATED;
#else
    char pid[16], expect[16], code[16], error[16];
    number(pid, probe.pid ? probe.pid : -1);
    number(expect, probe.pid ? b10_expected(probe.pid) : -1);
    number(code, probe.code);
    number(error, probe.error ? probe.error : -1);
    const char *labels[] = {"RESULT", "STOCK PID", "CHILD PID", "EXPECTED EXIT",
                            "CHILD EXIT", "ERRNO", "TARGET"};
    const char *values[] = {b10_label(probe.state), parent, pid, expect, code, error, "PFB10.ELF"};
    const char *revision = "B10 R1", *title = "CHILD ELF TEST";
    bool complete = probe.state == B10_PASS;
#endif
    _Static_assert(PF_LIST_PAGE_ROWS == sizeof values / sizeof values[0], "row mismatch");
    pf_clear(&surface, PF_COLOR_BG);
    pf_text_draw(&surface, PF_MARGIN, 28, "POCKETFORGE", 3, PF_COLOR_GAMING);
    pf_text_draw_right(&surface, W-PF_MARGIN, 32, revision, 2, PF_COLOR_DEVELOPER);
    pf_text_draw(&surface, PF_MARGIN, PF_LIST_TITLE_Y, title, 3, PF_COLOR_TEXT);
    for (unsigned i = 0; i < PF_LIST_PAGE_ROWS; i++) {
        int y = PF_LIST_Y + i * PF_LIST_PITCH;
        pf_rect(&surface, PF_MARGIN, y, PF_CONTENT_W, PF_LIST_ROW_H, PF_COLOR_SURFACE);
        pf_text_draw(&surface, PF_MARGIN+12, y+12, labels[i], 2, PF_COLOR_TEXT);
        unsigned color = i ? PF_COLOR_DEVELOPER :
                         complete ? PF_COLOR_GAMING : PF_COLOR_CONNECTED;
        pf_text_draw_right(&surface, W-PF_MARGIN-12, y+12, values[i], 2, color);
    }
    const char *hint = probe.state == B10_READY ? (input ? "X  RUN ONCE" : "NO INPUT") :
                       probe.pending ? "WAIT" : "PHOTO RESULT";
    pf_rect(&surface, PF_MARGIN, PF_FOOTER_RULE_Y, PF_CONTENT_W, 1, PF_COLOR_BORDER);
    pf_text_draw(&surface, PF_MARGIN, PF_FOOTER_Y+4, hint, 2, PF_COLOR_TEXT);
    pf_text_draw_right(&surface, W-PF_MARGIN, PF_FOOTER_Y+4, "SELECT + START  STOCK MENU",
                       2, PF_COLOR_MUTED);
    for (size_t i = 0; i < W*H; i++) {
        uint32_t c = pixels[i];
        unsigned r = (c>>19)&31u, g = (c>>10)&63u, b = (c>>3)&31u;
        frame[i] = (uint16_t)(format == RETRO_PIXEL_FORMAT_RGB565 ?
                              (r<<11)|(g<<5)|b : (r<<10)|((g>>1)<<5)|b);
    }
}

static void unload(void)
{
    loaded = false;
    armed = false;
    b10_finish(&probe);
}

API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){input=cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){audio_sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_init(void){r5_begin();unload();r5_mark(INIT_END);}
API void retro_deinit(void){r5_mark(DEINIT_ENTER);unload();r5_mark(DEINIT_END);}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge B10","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *game)
{
    r5_mark(LOAD_ENTER);
    unload();
    if (!game || !video || probe.pending) {
        r5_mark(LOAD_FAILED);
        return false;
    }
    b10_reset(&probe);
    format = RETRO_PIXEL_FORMAT_RGB565;
    if (!env || !env(10, &format)) format = RETRO_PIXEL_FORMAT_0RGB1555;
    loaded = true;
    dirty = true;
    r5_mark(LOAD_OK);
    return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){r5_mark(UNLOAD_ENTER);unload();r5_mark(UNLOAD_END);}
API void retro_reset(void){armed=false;}
API void retro_run(void)
{
    if (!loaded || !video) return;
    r5_mark(FIRST_RUN_ENTER);
    if (poll) poll();
    enum b10_state previous = probe.state;
    if (probe.pending) b10_poll(&probe);
    else if (probe.state == B10_READY && input && poll) {
        /* FC maps physical X to Libretro A (8). Require a neutral frame.
         * Suppress a simultaneous stock-menu shortcut. */
        bool down = input(0, 1, 0, 8) != 0;
        bool menu = input(0, 1, 0, 2) != 0 || input(0, 1, 0, 3) != 0;
        if (menu) r5_mark(MENU_KEY);
        if (down && armed && !menu) b10_start(&probe);
        armed = !down && !menu;
    }
    if (dirty || previous != probe.state) {
        draw();
        dirty = false;
    }
    video(frame, W, H, W*sizeof(uint16_t));
    if (audio) (void)audio(silence, 800);
    else if (audio_sample) for (unsigned i = 0; i < 800; i++) audio_sample(0,0);
    r5_mark(FIRST_RUN_END);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
