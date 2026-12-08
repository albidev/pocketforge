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
static bool loaded, exit_requested, shutdown_button_down;
static unsigned ticks, requests, previous, counts[16];
static enum { IDLE, REJECTED, ACCEPTED, NO_ENV } shutdown_status;
static void clear_diag(void) {
    ticks=0; requests=0; previous=0;
    exit_requested=false; shutdown_button_down=false; shutdown_status=IDLE;
    for(unsigned i=0;i<16;i++) counts[i]=0;
}
static enum retro_pixel_format format;
static void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint16_t c) {
    for(unsigned j=y;j<y+h;j++) for(unsigned i=x;i<x+w;i++) frame[j*W+i]=c;
}
/* Original 5x7 bitmap glyphs. */
static const uint8_t glyphs[][7] = {
    {14,17,17,31,17,17,17},
    {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,14},
    {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},
    {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13},
    {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10},
    {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},
    {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},
    {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},
    {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},
    {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
    {0,0,0,0,0,0,0},
    {0,4,4,31,4,4,0},
    {0,0,0,31,0,0,0}
};
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +-";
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
API void retro_init(void){logger=0; struct pf_log_callback cb={0}; if(env && env(27,&cb)) logger=cb.log; report("PF-DIAG-001 init");loaded=false;clear_diag();}
API void retro_deinit(void){report("PF-DIAG-001 deinit");loaded=false;logger=0;}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge PF-DIAG-001","0.3","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    loaded=false; clear_diag();
    if(!g || !video) return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env || !env(10,&format)) format=RETRO_PIXEL_FORMAT_0RGB1555;
    loaded=true;report(format==RETRO_PIXEL_FORMAT_RGB565?"PF-DIAG-001 load RGB565":"PF-DIAG-001 load 0RGB1555");return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){report("PF-DIAG-001 unload");loaded=false;}
API void retro_reset(void){clear_diag();}
static void number(unsigned x,unsigned y,unsigned n,unsigned digits,uint16_t c) {
    char buf[11]; buf[digits]=0;
    for(unsigned i=digits;i>0;i--) {buf[i-1]=(char)('0'+n%10u);n/=10u;}
    text(x,y,buf,2,c);
}
static void draw(unsigned mask) {
    const uint16_t bg=color(0x101713), panel=color(0x20332a), green=color(0x71f5a1),
        white=color(0xf1f5f2), muted=color(0x91aa9a), amber=color(0xf2bc68);
    static const char *const names[16]={"B","Y","SEL","START","UP","DOWN","LEFT","RIGHT","A","X","L1","R1","L2","R2","L3","R3"};
    rect(0,0,W,H,bg);
    rect(20,18,600,4,green);
    text(24,34,"POCKETFORGE",4,green);
    text(420,42,"DIAG 001",3,muted);
    text(24,78,"FRAMES",2,muted); number(112,78,ticks,10,white);
    text(330,78,format==RETRO_PIXEL_FORMAT_RGB565?"RGB565":"0RGB1555",2,white);
    text(24,104,input?"INPUT CALLBACK SET":"NO INPUT CALLBACK",2,muted);
    text(24,126,"LIVE INPUT - PRESS COUNT",2,green);
    for(unsigned i=0;i<16;i++) {
        unsigned x=24+(i%4)*150,y=150+(i/4)*51;
        bool down=(mask&(1u<<i))!=0;
        rect(x,y,142,45,down?green:panel);
        uint16_t ink=down?bg:white;
        text(x+6,y+5,names[i],2,ink);
        number(x+6,y+24,counts[i],5,ink);
    }
    rect(24,360,592,2,muted);
    text(24,373,"SHUTDOWN",2,muted);
    const char *status=shutdown_status==ACCEPTED?"ACCEPTED":shutdown_status==REJECTED?"REJECTED":shutdown_status==NO_ENV?"NO CALLBACK":"NOT REQUESTED";
    text(155,373,status,2,shutdown_status==REJECTED||shutdown_status==NO_ENV?amber:green);
    text(442,373,"REQ",2,muted); number(490,373,requests,5,white);
    text(24,405,"X+Y REQUEST SHUTDOWN",2,white);
    text(24,431,"SELECT+START - STOCK MENU",2,muted);
    rect(24,458,592,4,panel); rect(24,458,8+(ticks%60)*9,4,green);
}
API void retro_run(void){
    if(!loaded || !video) return;
    ticks++;
    if(ticks==1) report("PF-DIAG-001 first frame");
    if(poll) poll();
    unsigned mask=0;
    for(unsigned i=0;i<16;i++) {
        unsigned bit=1u<<i;
        if(input && input(0,1,0,i)) mask|=bit;
        if((mask&bit) && !(previous&bit) && counts[i]<99999u) counts[i]++;
    }
    previous=mask;
    const unsigned combo=(1u<<1)|(1u<<9);
    bool down=(mask&combo)==combo;
    bool edge=down && !shutdown_button_down;
    shutdown_button_down=down;
    if(edge && !exit_requested) {
        if(requests<99999u) requests++;
        report("PF-DIAG-001 shutdown requested");
        if(env) {
            exit_requested=env(7,0);
            shutdown_status=exit_requested?ACCEPTED:REJECTED;
            report(exit_requested?"PF-DIAG-001 shutdown accepted":"PF-DIAG-001 shutdown rejected");
        } else shutdown_status=NO_ENV;
        if(!loaded || !video) return;
    }
    draw(mask);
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
