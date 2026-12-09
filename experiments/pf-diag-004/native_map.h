#ifndef PF_NATIVE_MAP_H
#define PF_NATIVE_MAP_H
#include <stdbool.h>
#include <stdint.h>
/* REA-050: physical labels interpreted as decimal indices of word 0.
 * Board-specific, experimental. No inferred mapping for bits 1/2 or L3/R3.
 * FN is displayed independently, not injected into Libretro IDs.
 * Never merge aliased frontend input with the native mask. */
static inline unsigned pf_effective_digital(bool attached, uint32_t word0, unsigned libretro) {
    static const unsigned bits[14]={14,15,0,3,4,6,7,5,13,12,10,11,8,9};
    if(!attached) return libretro & 0xffffu;
    unsigned mask=0;
    for(unsigned id=0;id<14;id++)
        if(word0 & (UINT32_C(1)<<bits[id])) mask |= 1u<<id;
    return mask;
}
#endif
