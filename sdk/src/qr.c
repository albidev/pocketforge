#include "pf_qr.h"
#include "../vendor/qrcodegen/qrcodegen.h"
#include <string.h>
static void wipe(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
int pf_qr_draw(pf_surface *s,int x,int y,int side,const char *text){
    if(!s||!s->pixels||!text||side<=0||x<0||y<0||side>s->width||side>s->height||x>s->width-side||y>s->height-side)return -1;
    size_t n=0;while(n<256&&text[n])n++;
    if(!n||n==256)return -1;
    uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(15)],qr[qrcodegen_BUFFER_LEN_FOR_VERSION(15)];
    int rc=-1;
    if(qrcodegen_encodeText(text,tmp,qr,qrcodegen_Ecc_MEDIUM,1,15,qrcodegen_Mask_AUTO,true)){
        int size=qrcodegen_getSize(qr),scale=side/(size+8);
        if(scale>=3){
            int offset=(side-size*scale)/2;
            pf_rect(s,x,y,side,side,0xFFFFFFu);
            for(int j=0;j<size;j++)for(int i=0;i<size;i++)
                if(qrcodegen_getModule(qr,i,j))pf_rect(s,x+offset+i*scale,y+offset+j*scale,scale,scale,0x000000u);
            rc=0;
        }
    }
    wipe(tmp,sizeof tmp);wipe(qr,sizeof qr);return rc;
}
