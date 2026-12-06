#include "retro.h"
/* Freestanding GCC may emit memcpy for aggregate assignments. */
#if defined(__mips__)
__attribute__((visibility("hidden")))
void *memcpy(void *dst, const void *src, size_t n) {
    volatile unsigned char *d = dst;
    const volatile unsigned char *s = src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
    return dst;
}
#endif
#define API __attribute__((visibility("default")))
#define W 640u
#define H 480u
static retro_environment_t env;
typedef void (*pf_log_t)(int, const char *, ...);
struct pf_log_callback { pf_log_t log; };
static pf_log_t logger;
static void report(const char *message) { if(logger) logger(1, "%s\n", message); }
static retro_video_refresh_t video;
static retro_input_poll_t poll;
static retro_input_state_t input;
static retro_audio_sample_batch_t audio;
static retro_audio_sample_t sample;
static uint16_t frame[W*H];
static int16_t silence[1600];
static bool loaded, pressed, exit_requested;
static unsigned ticks;
static enum retro_pixel_format format;
static void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint16_t c) {
    for(unsigned j=y;j<y+h;j++) for(unsigned i=x;i<x+w;i++) frame[j*W+i]=c;
}
/* Original 5x7 glyphs for the diagnostic title. */
static const uint8_t glyphs[][7] = {
 {30,17,17,30,16,16,16}, {14,17,17,17,17,17,14},
 {14,17,16,16,16,17,14}, {17,18,20,24,20,18,17},
 {31,16,16,30,16,16,31}, {31,4,4,4,4,4,4},
 {31,16,16,30,16,16,16}, {30,17,17,30,20,18,17},
 {14,17,16,23,17,17,14}, {17,17,17,31,17,17,17},
 {16,16,16,16,16,16,31}, {17,17,17,21,21,21,10},
 {30,17,17,17,17,17,30}, {0,0,0,0,0,0,0},
 {14,17,19,21,25,17,14}
};
static const char alphabet[]="POCKETFRGHLWD 0";
static uint16_t color(unsigned rgb) {
    unsigned r=(rgb>>19)&31,g=(rgb>>10)&63,b=(rgb>>3)&31;
    return (uint16_t)(format==RETRO_PIXEL_FORMAT_RGB565 ? (r<<11)|(g<<5)|b : (r<<10)|((g>>1)<<5)|b);
}
static void text(unsigned x,unsigned y,const char *s,unsigned scale,uint16_t c) {
    for(;*s;s++,x+=6*scale) {
        unsigned k=0; while(alphabet[k] && alphabet[k]!=*s) k++;
        if(!alphabet[k]) continue;
        for(unsigned j=0;j<7;j++) for(unsigned i=0;i<5;i++)
            if(glyphs[k][j]&(16u>>i)) rect(x+i*scale,y+j*scale,scale,scale,c);
    }
}
API unsigned retro_api_version(void){return 1;}
API void retro_set_environment(retro_environment_t cb){env=cb;}
API void retro_set_video_refresh(retro_video_refresh_t cb){video=cb;}
API void retro_set_audio_sample(retro_audio_sample_t cb){sample=cb;}
API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb){audio=cb;}
API void retro_set_input_poll(retro_input_poll_t cb){poll=cb;}
API void retro_set_input_state(retro_input_state_t cb){input=cb;}
API void retro_init(void){logger=0; struct pf_log_callback cb={0}; if(env && env(27,&cb)) logger=cb.log; report("PF-000 init");loaded=false;pressed=false;exit_requested=false;ticks=0;}
API void retro_deinit(void){report("PF-000 deinit");loaded=false;logger=0;}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge PF-000","0.1","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    loaded=false; pressed=false; exit_requested=false; ticks=0;
    if(!g || !video) return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env || !env(10,&format)) format=RETRO_PIXEL_FORMAT_0RGB1555;
    loaded=true;report(format==RETRO_PIXEL_FORMAT_RGB565?"PF-000 load RGB565":"PF-000 load 0RGB1555");return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){report("PF-000 unload");loaded=false;}
API void retro_reset(void){pressed=false;exit_requested=false;}
API void retro_run(void){
    if(!loaded || !video) return;
    ticks++;
    if(ticks==1) report("PF-000 first frame");
    if(poll) poll();
    if(input && input(0,1,0,8) && !pressed) {pressed=true;report("PF-000 A input");}
    if(input && input(0,1,0,0) && !exit_requested && env) {exit_requested=true; report("PF-000 shutdown requested"); (void)env(7,0);}
    rect(0,0,W,H,color(0x101713));
    rect(24,24,592,432,color(0x1a2420));
    rect(24,24,592,4,color(0x71f5a1));
    text(48,55,"POCKETFORGE",4,color(0x71f5a1));
    text(100,185,"HELLO WORLD",6,color(0xf1f5f2));
    text(48,320,"PF 000",4,color(0x91aa9a));
    rect(48,380,544,24,color(pressed?0x71f5a1:0x34463b));
    rect(48,420,8+(ticks%60)*8,4,color(0x71f5a1));
    video(frame,W,H,W*sizeof(uint16_t));
    if(audio) (void)audio(silence,800);
    else if(sample) for(unsigned i=0;i<800;i++) sample(0,0);
}
API size_t retro_serialize_size(void){return 0;}
API bool retro_serialize(void *p,size_t n){(void)p;(void)n;return false;}
API bool retro_unserialize(const void *p,size_t n){(void)p;(void)n;return false;}
API void retro_cheat_reset(void){}
API void retro_cheat_set(unsigned i,bool e,const char *c){(void)i;(void)e;(void)c;}
API unsigned retro_get_region(void){return 0;}
API void *retro_get_memory_data(unsigned i){(void)i;return 0;}
API size_t retro_get_memory_size(unsigned i){(void)i;return 0;}
