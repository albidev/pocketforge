#define _POSIX_C_SOURCE 200809L
#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
static char path[]="/tmp/pf-diag-004.XXXXXX";
static int id=-1;
static void cleanup(void){if(id>=0) (void)shmctl(id,IPC_RMID,NULL);(void)unlink(path);}
static uint16_t screen[640*480];
static unsigned frames,polls,reads,analog_reads,mask,audio_frames;
static bool rgb=true;
static bool env(unsigned cmd,void *p){assert(cmd!=7);if(cmd==10){assert(*(enum retro_pixel_format*)p==RETRO_PIXEL_FORMAT_RGB565);return rgb;}return false;}
static void video(const void *p,unsigned w,unsigned h,size_t pitch){assert(p&&w==640&&h==480&&pitch==1280);memcpy(screen,p,sizeof screen);frames++;}
static void poll(void){polls++;}
static int16_t input(unsigned p,unsigned d,unsigned i,unsigned k){assert(p==0);if(d==1){assert(i==0&&k<16);reads++;return (mask>>k)&1u;}assert(d==5&&((i<2&&k<2)||(i==2&&(k==12||k==13))));analog_reads++;return 0;}
static size_t audio(const int16_t *p,size_t n){assert(n==800);for(size_t i=0;i<2*n;i++)assert(!p[i]);audio_frames+=n;return n;}
static uint16_t bitcell(unsigned word,unsigned bit){unsigned i=31-bit;return screen[(158+word*83+(i/16)*30)*640+8+(i%16)*39];}
static uint16_t logical(unsigned bit){return screen[(350+(bit/8)*28)*640+8+(bit%8)*79];}
static unsigned attachments(void){struct shmid_ds ds;assert(!shmctl(id,IPC_STAT,&ds));return (unsigned)ds.shm_nattch;}
#define GET(ret,n,args) ret (*n) args=(ret (*) args)dlsym(h,#n);assert(n)
int main(int argc,char **argv){
    assert(argc==2);int fd=mkstemp(path);assert(fd>=0);assert(!close(fd));assert(!atexit(cleanup));assert(!setenv("PF_DIAG_TEST_PATH",path,1));key_t key=ftok(path,0x61);assert(key!=(key_t)-1&&key!=IPC_PRIVATE);
    void *h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!h){puts(dlerror());return 1;}
    GET(unsigned,retro_api_version,(void));GET(void,retro_init,(void));GET(void,retro_deinit,(void));GET(void,retro_set_environment,(retro_environment_t));GET(void,retro_set_video_refresh,(retro_video_refresh_t));GET(void,retro_set_input_poll,(retro_input_poll_t));GET(void,retro_set_input_state,(retro_input_state_t));GET(void,retro_set_audio_sample_batch,(retro_audio_sample_batch_t));GET(bool,retro_load_game,(const struct retro_game_info*));GET(void,retro_run,(void));GET(void,retro_unload_game,(void));GET(void,retro_reset,(void));GET(void,retro_get_system_info,(struct retro_system_info*));
    assert(retro_api_version()==1);struct retro_system_info info;retro_get_system_info(&info);assert(!strcmp(info.valid_extensions,"nes")&&info.need_fullpath);
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);retro_set_input_poll(poll);retro_set_input_state(input);retro_set_audio_sample_batch(audio);
    struct retro_game_info g={"synthetic.nes",NULL,0,NULL};retro_run();assert(!frames);assert(!retro_load_game(NULL));
    assert(retro_load_game(&g));retro_run();assert(shmget(key,0,0)<0);uint16_t idle=bitcell(0,16),fnidle=screen[105*640+8],logicidle=logical(8);mask=1u<<8;retro_run();assert(logical(8)!=logicidle);retro_unload_game();
    puts("PASS missing IPC preserves Libretro fallback");
    id=shmget(key,12,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);assert(retro_load_game(&g));retro_run();assert(!attachments());retro_unload_game();assert(!shmctl(id,IPC_RMID,NULL));id=-1;
    id=shmget(key,8,IPC_CREAT|IPC_EXCL|0600);assert(id>=0);volatile uint32_t *p=shmat(id,NULL,0);assert(p!=(void*)-1);p[0]=0;p[1]=0;
    assert(retro_load_game(&g));assert(attachments()==2);mask=0;retro_run();assert(bitcell(0,16)==idle);
    for(unsigned word=0;word<2;word++)for(unsigned bit=0;bit<32;bit++){p[0]=0;p[1]=0;p[word]=UINT32_C(1)<<bit;retro_run();for(unsigned w=0;w<2;w++)for(unsigned b=0;b<32;b++)assert((bitcell(w,b)!=idle)==(word==w&&bit==b));assert((screen[105*640+8]!=fnidle)==(word==0&&bit==16));assert(p[word]==(UINT32_C(1)<<bit));}
    /* Independent oracle: physical bit -> canonical Libretro ID, or unmapped. */
    static const int expected[32]={2,-1,-1,3,4,7,5,6,12,13,10,11,9,8,0,1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    for(unsigned bit=0;bit<32;bit++) {
        p[0]=UINT32_C(1)<<bit; p[1]=0xffffffffu;
        mask=0xffffu; /* deliberately conflicting frontend */
        retro_run();
        for(unsigned j=0;j<16;j++) assert((logical(j)!=logicidle)==(expected[bit]==(int)j));
    }
    p[0]=0;p[1]=0;mask=0xffffu;retro_run();
    for(unsigned j=0;j<16;j++) assert(logical(j)==logicidle);
    p[0]=(1u<<12);mask=1u<<8;retro_run();assert(logical(9)!=logicidle&&logical(8)==logicidle);
    p[0]=(1u<<15);mask=1u<<0;retro_run();assert(logical(1)!=logicidle&&logical(0)==logicidle);
    static const unsigned pairs[][2]={{12,13},{14,15},{8,10},{9,11}};
    for(unsigned k=0;k<4;k++) {
        p[0]=(1u<<pairs[k][0])|(1u<<pairs[k][1]);retro_run();
        for(unsigned j=0;j<16;j++) assert((logical(j)!=logicidle)==(expected[pairs[k][0]]==(int)j||expected[pairs[k][1]]==(int)j));
        p[0]=0;retro_run();for(unsigned j=0;j<16;j++) assert(logical(j)==logicidle);
    }
    puts("PASS native X/Y independent of aliased A/B, shoulders, pairs, release, ignored word1 and unknown bits");
    p[0]=0x10000;p[1]=0x80000000;mask=(1u<<1)|(1u<<9);retro_run();assert(bitcell(0,16)!=idle&&bitcell(1,31)!=idle);assert(logical(1)==logicidle&&logical(9)==logicidle);assert(attachments()==2);
    retro_reset();retro_run();assert(bitcell(0,16)!=idle);retro_unload_game();assert(attachments()==1);unsigned before=frames;retro_run();assert(frames==before);
    rgb=false;assert(retro_load_game(&g));retro_run();assert(attachments()==2);retro_deinit();assert(attachments()==1);assert(!shmdt((const void*)p));assert(!attachments());assert(!shmctl(id,IPC_RMID,NULL));id=-1;
    assert(frames==polls&&reads==frames*16&&analog_reads==frames*6&&audio_frames==frames*800);assert(!dlclose(h));puts("PASS all 64 native bits, FN candidate, logical fallback, no shutdown, detach/relaunch");return 0;
}
