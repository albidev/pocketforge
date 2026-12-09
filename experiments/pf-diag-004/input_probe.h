#ifndef PF_INPUT_PROBE_H
#define PF_INPUT_PROBE_H
#include "retro.h"
/* Raw standard Libretro queries, not a physical controller mapping. */
struct pf_input_snapshot { unsigned digital; int16_t axes[4], triggers[2]; };
static inline void pf_input_read(struct pf_input_snapshot *s, retro_input_state_t cb) {
    s->digital=0;
    for(unsigned i=0;i<16;i++) if(cb && cb(0,1,0,i)) s->digital|=1u<<i;
    for(unsigned i=0;i<4;i++) s->axes[i]=cb?cb(0,5,i/2,i%2):0;
    for(unsigned i=0;i<2;i++) s->triggers[i]=cb?cb(0,5,2,12+i):0;
}
#endif
