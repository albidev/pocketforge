#ifndef PF_OWNER_KEY_H
#define PF_OWNER_KEY_H
#include "pf_keyboard.h"
static inline int pf_owner_decode_half(const pf_keyboard *k,unsigned char *out){
    if(k->length!=32)return 0;
    for(unsigned i=0;i<32;i++){
        char c=k->value[i];
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return 0;
    }
    for(unsigned i=0;i<16;i++){
        unsigned a=(unsigned char)k->value[2*i],b=(unsigned char)k->value[2*i+1];
        a=a<='9'?a-'0':(a|32)-'a'+10;b=b<='9'?b-'0':(b|32)-'a'+10;
        out[i]=(unsigned char)(a*16+b);
    }
    return 1;
}
#endif
