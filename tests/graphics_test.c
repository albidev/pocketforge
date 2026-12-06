#include <assert.h>
#include <stddef.h>
#include "pf_graphics.h"
int main(void) {
    uint32_t p[12]={0};
    pf_surface s={p,3,3,4};
    pf_rect(&s,-1,-1,3,3,0xffffff);
    assert(p[0]==0xffffff && p[1]==0xffffff && p[4]==0xffffff && p[5]==0xffffff);
    assert(p[2]==0 && p[3]==0 && p[8]==0);
    pf_clear(&s,0x123456);
    assert(p[10]==0x123456 && p[11]==0);
    pf_rect(&s,2147483647,0,2147483647,1,0);
    assert(p[0]==0x123456);
    /* Hash ignores stride padding and is the documented FNV-1a 32. */
    uint32_t h=pf_surface_hash(&s);
    p[3]=0xabcdef; p[7]=0x1;
    assert(pf_surface_hash(&s)==h);
    p[4]=0x123457;
    assert(pf_surface_hash(&s)!=h);
    uint32_t one=0x00010203; pf_surface t={&one,1,1,1};
    assert(pf_surface_hash(&t)==0x43f747f9u);
    assert(pf_surface_hash(NULL)==0);
    return 0;
}
