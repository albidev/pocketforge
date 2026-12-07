#include "pf_keyboard.h"
#include <assert.h>
#include <string.h>
int main(void){
    for(unsigned ch='a';ch<='z';ch++)
        assert(memcmp(pf_keyboard_glyph((unsigned char)ch),pf_keyboard_glyph((unsigned char)(ch-'a'+'A')),7)!=0);
    for(unsigned ch=33;ch<=126;ch++)
        assert(pf_keyboard_glyph((unsigned char)ch)!=0);
    pf_keyboard k;
    pf_keyboard_init(&k,63,1);
    for(unsigned i=0;i<63;i++)assert(pf_keyboard_insert(&k,'a'));
    assert(!pf_keyboard_insert(&k,'b')&&k.length==63);
    k.focus=42;pf_keyboard_input(&k,PF_ACCEPT);assert(k.length==62);
    k.focus=43;pf_keyboard_input(&k,PF_ACCEPT);assert(k.reveal);
    k.focus=39;pf_keyboard_input(&k,PF_DOWN);assert(k.focus==44);
    pf_keyboard_input(&k,PF_UP);assert(k.focus==38);
    pf_keyboard_input(&k,PF_BACK);assert(k.result==-1&&k.length==0);
    for(unsigned i=0;i<64;i++)assert(k.value[i]==0);
    pf_keyboard_init(&k,32,0);assert(!pf_keyboard_insert(&k,10));
    assert(pf_keyboard_insert(&k,'A')&&pf_keyboard_insert(&k,'a'));
    assert(!strcmp(k.value,"Aa"));
    k.focus=44;pf_keyboard_input(&k,PF_ACCEPT);assert(k.result==1);
    assert(!pf_keyboard_insert(&k,'x'));pf_keyboard_clear(&k);
    return 0;
}
