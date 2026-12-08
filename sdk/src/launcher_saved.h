#ifndef PF_LAUNCHER_SAVED_H
#define PF_LAUNCHER_SAVED_H
#include "pf_launcher.h"

static inline int saved_screen(int opened){
    return opened==PF_SCREEN_FAVORITES||opened==PF_SCREEN_RECENT;
}

/* Internal. On a saved screen these helpers access only its validated store rows. */
uint32_t pf_saved_count(const pf_launcher *s);
const char *pf_saved_id(const pf_launcher *s,uint32_t row);
void pf_saved_focus(pf_launcher *s,uint32_t row);
void pf_saved_refresh(pf_launcher *s,const char *preferred_id);
#endif
