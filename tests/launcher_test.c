#include <assert.h>
#include "pf_launcher.h"
int main(void){
    pf_launcher s={0,0};
    pf_launcher_input(&s,PF_LEFT);assert(s.selected==0);
    pf_launcher_input(&s,PF_RIGHT);assert(s.selected==1);
    pf_launcher_input(&s,PF_DOWN);assert(s.selected==3);
    pf_launcher_input(&s,PF_ACCEPT);assert(s.opened);
    pf_launcher_input(&s,PF_LEFT);assert(s.selected==3);
    pf_launcher_input(&s,PF_BACK);assert(!s.opened);
    pf_launcher_input(&s,PF_UP);assert(s.selected==1);
    return 0;
}
