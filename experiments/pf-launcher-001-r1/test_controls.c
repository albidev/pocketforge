#include "controls.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct pf_nav n={0};
    /* Independent oracle in SDK action order. */
    const unsigned bits[]={4,6,7,5,13,14,15,10,11};
    for(unsigned i=0;i<9;i++){
        assert(pf_nav_step(&n,true,0,0xffff)==PF_NAV_NONE);
        assert(pf_nav_step(&n,true,1u<<bits[i],0xffff)==(int)i);
        assert(pf_nav_step(&n,true,1u<<bits[i],0xffff)==PF_NAV_NONE);
    }
    assert(pf_nav_step(&n,true,0,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,1u<<12,1u<<8)==PF_NAV_NONE); /* X != A */
    assert(pf_nav_step(&n,true,0,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,(1u<<13)|(1u<<14),0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,1u<<13,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,0,0)==PF_NAV_NONE);
    for(unsigned i=0;i<3;i++){
        const unsigned modifiers[]={0,3,16};
        assert(pf_nav_step(&n,true,(1u<<modifiers[i])|(1u<<13),0)==PF_NAV_NONE);
        assert(pf_nav_step(&n,true,1u<<13,0)==PF_NAV_NONE);
        assert(pf_nav_step(&n,true,0,0)==PF_NAV_NONE);
    }
    assert(pf_nav_step(&n,false,0,1u<<8)==PF_NAV_NONE); /* backend switch held */
    assert(pf_nav_step(&n,false,0,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,false,0,1u<<8)==4);
    assert(pf_nav_step(&n,false,0,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,false,0,1u<<1)==PF_NAV_NONE); /* no fallback search */
    assert(pf_nav_step(&n,false,0,1u<<10)==PF_NAV_NONE); /* no fallback shoulder */
    assert(pf_nav_step(&n,true,1u<<13,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,0,0)==PF_NAV_NONE);
    assert(pf_nav_step(&n,true,1u<<13,0)==4);
    puts("PASS 9 SDK actions, native precedence, held keys, ambiguous pairs, stock modifiers, backend transitions and fallback");
}
