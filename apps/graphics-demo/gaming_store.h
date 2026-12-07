#ifndef PF_DESKTOP_GAMING_STORE_H
#define PF_DESKTOP_GAMING_STORE_H
#include "pf_launcher.h"

/* Desktop adapter owns persistence; the portable launcher never writes files. */
static void pf_desktop_save_gaming_if_dirty(pf_launcher *state,
                                            const char *gaming_root){
    if(state&&state->gaming_dirty&&state->gaming){
        state->gaming_save_status=pf_gs_save(state->gaming,gaming_root);
        state->gaming_dirty=0;
    }
}
#endif
