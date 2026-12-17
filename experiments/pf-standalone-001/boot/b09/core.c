/* B09: one read-only snapshot per content load. No process or device control. */
#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include "snapshot.h"
#include "pf_text.h"
#include "pf_theme.h"
#include <fcntl.h>
#include <unistd.h>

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
static bool loaded;

#ifdef PF_B09_TEST
extern int read_probe(const char *, unsigned char *, size_t);
#else
static int read_probe(const char *path, unsigned char *data, size_t limit)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return -1;
    size_t used = 0;
    int result = -1;
    /* Require EOF even at the exact limit. Bound short reads too. */
    for (unsigned attempt = 0; attempt < 32; attempt++) {
        unsigned char extra;
        ssize_t n = used < limit ? read(fd, data + used, limit - used) : read(fd, &extra, 1);
        if (!n) { result = (int)used; break; }
        if (n < 0 || used == limit) break;
        used += (size_t)n;
    }
    return close(fd) ? -1 : result;
}
#endif

static void draw(const pf_snapshot *snap)
{
    static const char *labels[FIELD_COUNT] = {
        "LINUX MEMTOTAL", "DT LENGTH HEX", "CMD ROOT", "CMD INIT",
        "PID 1 NAME", "ROOT FS", "SD NOEXEC"
    };
    pf_clear(&surface, PF_COLOR_BG);
    pf_text_draw(&surface, PF_MARGIN, 28, "POCKETFORGE", 3, PF_COLOR_GAMING);
    pf_text_draw_right(&surface, W-PF_MARGIN, 32, "B09 R1", 2, PF_COLOR_DEVELOPER);
    pf_text_draw(&surface, PF_MARGIN, PF_LIST_TITLE_Y, "STOCK BOOT SNAPSHOT", 3, PF_COLOR_TEXT);
    for (unsigned i = 0; i < FIELD_COUNT; i++) {
        int y = PF_LIST_Y + i * PF_LIST_PITCH;
        pf_rect(&surface, PF_MARGIN, y, PF_CONTENT_W, PF_LIST_ROW_H, PF_COLOR_SURFACE);
        pf_text_draw(&surface, PF_MARGIN+12, y+12, labels[i], 2, PF_COLOR_TEXT);
        pf_text_draw_right(&surface, W-PF_MARGIN-12, y+12, snap->value[i], 2, PF_COLOR_DEVELOPER);
    }
    pf_rect(&surface, PF_MARGIN, PF_FOOTER_RULE_Y, PF_CONTENT_W, 1, PF_COLOR_BORDER);
    pf_text_draw(&surface, PF_MARGIN, PF_FOOTER_Y+4, "SELECT + START  STOCK MENU", 2, PF_COLOR_TEXT);
    pf_text_draw_right(&surface, W-PF_MARGIN, PF_FOOTER_Y+4, "READ ONLY", 2, PF_COLOR_MUTED);
    for (size_t i = 0; i < W*H; i++) {
        uint32_t c = pixels[i];
        unsigned r = (c>>19)&31u, g = (c>>10)&63u, b = (c>>3)&31u;
        frame[i] = (uint16_t)(format == RETRO_PIXEL_FORMAT_RGB565 ?
                              (r<<11)|(g<<5)|b : (r<<10)|((g>>1)<<5)|b);
    }
}

API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){(void)cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){audio_sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_init(void){loaded=false;}
API void retro_deinit(void){loaded=false;}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge B09","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *game)
{
    loaded = false;
    if (!game || !video) return false;
    format = RETRO_PIXEL_FORMAT_RGB565;
    if (!env || !env(10, &format)) format = RETRO_PIXEL_FORMAT_0RGB1555;
    pf_snapshot snap;
    pf_collect(&snap, read_probe);
    draw(&snap);
    loaded = true;
    return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){loaded=false;}
API void retro_reset(void){}
API void retro_run(void)
{
    if (!loaded || !video) return;
    if (poll) poll();
    video(frame, W, H, W*sizeof(uint16_t));
    if (audio) (void)audio(silence, 800);
    else if (audio_sample) for (unsigned i = 0; i < 800; i++) audio_sample(0,0);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
