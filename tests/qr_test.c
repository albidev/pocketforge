#include "pf_qr.h"
#include <assert.h>
static uint32_t pixels[320*320];
int main(void){
    pf_surface s={pixels,320,320,320};
    pf_clear(&s,0);
    assert(!pf_qr_draw(&s,0,0,320,"https://login.tailscale.com/a/example"));
    assert(pixels[0]==0xFFFFFFu&&pixels[319]==0xFFFFFFu);
    unsigned black=0,white=0;
    for(unsigned i=0;i<320*320;i++){black+=pixels[i]==0;white+=pixels[i]==0xFFFFFFu;}
    assert(black>1000&&white>1000&&black+white==320*320);
    uint32_t hash=pf_surface_hash(&s);
    assert(!pf_qr_draw(&s,0,0,320,"https://login.tailscale.com/a/example")&&hash==pf_surface_hash(&s));
    assert(pf_qr_draw(&s,0,0,20,"example")<0&&hash==pf_surface_hash(&s));
    assert(pf_qr_draw(&s,-1,0,320,"example")<0);
    return 0;
}
