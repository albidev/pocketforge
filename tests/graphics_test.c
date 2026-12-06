#include <assert.h>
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
    return 0;
}
