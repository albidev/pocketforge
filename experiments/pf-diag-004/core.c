#include "retro.h"
#include "input_probe.h"
#include "input_ipc.h"
#include "native_map.h"
#include <errno.h>
#ifdef PF_DIAG_TEST
#include <stdlib.h>
#endif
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
static bool loaded, attached;
static unsigned ticks, ipc_error;
static struct pf_input_ipc ipc;
static struct pf_input_sample native, delta;
static struct pf_input_snapshot raw;
static void clear_diag(void) {
    ticks=0; native.word0=0; native.word1=0; delta.word0=0; delta.word1=0;
    pf_input_read(&raw,0);
}
static void close_ipc(void) {
    attached=false;
    if(!pf_input_detach(&ipc)) ipc_error=(unsigned)errno;
}
static void open_ipc(void) {
    ipc_error=0;
    close_ipc();
    if(ipc.words) return;
#ifdef PF_DIAG_TEST
    const char *path=getenv("PF_DIAG_TEST_PATH");
#else
    const char *path="/tmp/joy_key";
#endif
    attached=pf_input_attach(&ipc,path);
    if(!attached) ipc_error=(unsigned)errno;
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
API void retro_init(void){logger=0; struct pf_log_callback cb={0}; if(env && env(27,&cb)) logger=cb.log; report("PF-DIAG-004 init");loaded=false;close_ipc();clear_diag();}
API void retro_deinit(void){report("PF-DIAG-004 deinit");loaded=false;close_ipc();logger=0;}
API void retro_get_system_info(struct retro_system_info *i){*i=(struct retro_system_info){"PocketForge PF-DIAG-004","0.6","nes",true,false};}
API void retro_get_system_av_info(struct retro_system_av_info *i){*i=(struct retro_system_av_info){{W,H,W,H,4.0f/3.0f},{60.0,48000.0}};}
API void retro_set_controller_port_device(unsigned p,unsigned d){(void)p;(void)d;}
API bool retro_load_game(const struct retro_game_info *g){
    loaded=false; close_ipc(); clear_diag();
    if(!g || !video) return false;
    format=RETRO_PIXEL_FORMAT_RGB565;
    if(!env || !env(10,&format)) format=RETRO_PIXEL_FORMAT_0RGB1555;
    open_ipc();loaded=true;report(format==RETRO_PIXEL_FORMAT_RGB565?"PF-DIAG-004 load RGB565":"PF-DIAG-004 load 0RGB1555");return true;
}
API bool retro_load_game_special(unsigned t,const struct retro_game_info *g,size_t n){(void)t;(void)g;(void)n;return false;}
API void retro_unload_game(void){report("PF-DIAG-004 unload");loaded=false;close_ipc();}
API void retro_reset(void){clear_diag();}
static void number(unsigned x,unsigned y,unsigned n,unsigned digits,uint16_t c) {
    char buf[11]; buf[digits]=0;
    for(unsigned i=digits;i>0;i--) {buf[i-1]=(char)('0'+n%10u);n/=10u;}
    text(x,y,buf,2,c);
}
static void signed_number(unsigned x,unsigned y,int16_t v,uint16_t c) {
    int n=v;
    text(x,y,n<0?"-":"+",2,c);
    number(x+12,y,(unsigned)(n<0?-n:n),5,c);
}
static void hexword(unsigned x,unsigned y,uint32_t v,uint16_t c) {
    static const char digits[]="0123456789ABCDEF";
    char buf[9]; buf[8]=0;
    for(unsigned i=8;i>0;i--) {buf[i-1]=digits[v&15u];v>>=4;}
    text(x,y,buf,3,c);
}
static void bitgrid(unsigned y,uint32_t word,uint16_t panel,uint16_t green,uint16_t white,uint16_t bg) {
    for(unsigned bit=0;bit<32;bit++) {
        unsigned i=31-bit,x=8+(i%16)*39, yy=y+(i/16)*30;
        bool on=(word&(UINT32_C(1)<<bit))!=0;
        rect(x,yy,35,26,on?green:panel);
        number(x+5,yy+6,bit,2,on?bg:white);
    }
}
static void draw(void) {
    const unsigned mask=pf_effective_digital(attached,native.word0,raw.digital);
    const uint16_t bg=color(0x101713), panel=color(0x20332a), green=color(0x71f5a1),
        white=color(0xf1f5f2), muted=color(0x91aa9a), amber=color(0xf2bc68);
    static const char *const names[16]={"B","Y","SEL","START","UP","DOWN","LEFT","RIGHT","A","X","L1","R1","L2","R2","L3","R3"};
    rect(0,0,W,H,bg); rect(0,0,W,4,green);
    text(8,12,"POCKETFORGE",4,green); text(464,18,"DIAG 004",3,muted);
    text(8,50,attached?"IPC ATTACHED READ ONLY":"IPC NOT ATTACHED",2,attached?green:amber);
    if(!attached){text(400,50,"ERR",2,amber);number(448,50,ipc_error,5,white);}
    else text(400,50,"LIVE UNKNOWN",2,muted);
    text(8,77,"WORD 0",2,muted); hexword(110,74,native.word0,white);
    text(320,77,"WORD 1",2,muted);hexword(422,74,native.word1,white);
    bool fn=attached&&(native.word0&UINT32_C(0x10000));
    rect(8,105,624,26,fn?green:panel);
    text(16,111,"FN BIT 16",2,fn?bg:white);
    text(470,111,attached?(fn?"ON":"OFF"):"UNKNOWN",2,fn?bg:white);
    text(8,140,"WORD 0 BITS",2,green);bitgrid(158,native.word0,panel,green,white,bg);
    text(8,223,"WORD 1 BITS",2,green);bitgrid(241,native.word1,panel,green,white,bg);
    text(8,306,"LAST DELTA",2,muted);hexword(150,303,delta.word0,white);hexword(422,303,delta.word1,white);
    text(8,330,attached?"NATIVE DIGITAL IDS":"LIBRETRO FALLBACK",2,green);
    text(310,330,"LR RAW",2,muted);
    hexword(400,326,raw.digital,white);
    for(unsigned i=0;i<16;i++) {
        unsigned x=8+(i%8)*79,y=350+(i/8)*28;
        bool on=(mask&(1u<<i))!=0;
        rect(x,y,70,25,on?green:panel);
        text(x+4,y+5,attached&&i>=14?"NA":names[i],2,on?bg:white);
    }
    text(8,412,"LX",2,muted);signed_number(42,412,raw.axes[0],white);
    text(160,412,"LY",2,muted);signed_number(194,412,raw.axes[1],white);
    text(320,412,"RX",2,muted);signed_number(354,412,raw.axes[2],white);
    text(480,412,"RY",2,muted);signed_number(514,412,raw.axes[3],white);
    text(8,433,"L2",2,muted);signed_number(42,433,raw.triggers[0],white);
    text(160,433,"R2",2,muted);signed_number(194,433,raw.triggers[1],white);
    text(8,455,"SELECT+START - STOCK MENU",2,muted);
    rect(0,474,W,6,panel);rect(0,474,8+(ticks%60)*10,6,green);
}
API void retro_run(void){
    if(!loaded || !video) return;
    ticks++;
    if(ticks==1) report("PF-DIAG-004 first frame");
    if(poll) poll();
    pf_input_read(&raw,input);
    if(attached) {
        struct pf_input_sample next;
        if(pf_input_sample(&ipc,&next)) {
            uint32_t d0=native.word0^next.word0,d1=native.word1^next.word1;
            if(d0||d1){delta.word0=d0;delta.word1=d1;}
            native=next;
        } else {
            ipc_error=(unsigned)errno;close_ipc();
            native.word0=0;native.word1=0;delta.word0=0;delta.word1=0;
        }
    }
    draw();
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
