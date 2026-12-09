#ifndef PF_LAB_CONTROLS_H
#define PF_LAB_CONTROLS_H
#include "native_map.h"
/* Canonical Libretro digital IDs -> existing SDK action enum order.
 * Dispatch only one unambiguous navigation action per press. Require a
 * neutral sample after launch, backend change or system modifier/chord. */
#define PF_NAV_NONE (-1)
struct pf_nav { bool armed; bool known; bool native; };
static inline int pf_nav_step(struct pf_nav *s, bool native, uint32_t word, unsigned lr)
{
    const unsigned mask=pf_effective_digital(native,word,lr);
    const unsigned reserved=(1u<<2)|(1u<<3); /* SELECT / START */
    const unsigned nav=(1u<<4)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<8)|(1u<<0)|
                       (native?((1u<<1)|(1u<<10)|(1u<<11)):0u);
    const bool fn=native&&(word&UINT32_C(0x10000));
    if(!s->known||s->native!=native){s->known=true;s->native=native;s->armed=false;}
    if(fn||(mask&reserved)){s->armed=false;return PF_NAV_NONE;}
    unsigned down=mask&nav;
    if(!down){s->armed=true;return PF_NAV_NONE;}
    if(!s->armed)return PF_NAV_NONE;
    s->armed=false;
    /* Do not interpret combinations of navigation inputs as two actions. */
    if(down&(down-1u))return PF_NAV_NONE;
    static const unsigned ids[]={4,5,6,7,8,0,1,10,11};
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++)if(down==(1u<<ids[i]))return (int)i;
    return PF_NAV_NONE;
}
#endif
