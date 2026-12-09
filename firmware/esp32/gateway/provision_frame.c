#include "provision_frame.h"
#include <string.h>
void pf_provision_frame_clear(pf_provision_frame *f){
    if(f){volatile unsigned char *p=(volatile unsigned char*)f;for(size_t i=0;i<sizeof *f;i++)p[i]=0;}
}
int pf_provision_frame_begin(pf_provision_frame *f,uint32_t now,size_t total){
    if(!f)return -1;
    pf_provision_frame_clear(f);
    if(total<17||total>PF_ENVELOPE_MAX)return -1;
    f->total=total;f->started=now;f->active=1;return 0;
}
static int hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
int pf_provision_frame_append(pf_provision_frame *f,uint32_t now,size_t offset,const char *data){
    if(!f)return -1;
    if(!f->active||(uint32_t)(now-f->started)>=60000u||offset!=f->used||!data)goto fail;
    size_t n=0;while(n<=64&&data[n])n++;
    if(!n||n>64||n%2||f->used>f->total||n/2>f->total-f->used)goto fail;
    for(size_t i=0;i<n;i+=2){int a=hex(data[i]),b=hex(data[i+1]);if(a<0||b<0)goto fail;f->bytes[f->used++]=(unsigned char)(a*16+b);}
    return 0;
fail:
    pf_provision_frame_clear(f);return -1;
}
int pf_provision_frame_complete(const pf_provision_frame *f,uint32_t now){
    return f&&f->active&&f->total>=17&&f->total<=PF_ENVELOPE_MAX&&f->used==f->total&&(uint32_t)(now-f->started)<60000u;
}
