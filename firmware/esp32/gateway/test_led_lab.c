#include "led_lab.h"
#include "command_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(pf_led_lab_matches("LED TEST"));
    const char *invalid[]={NULL,"LED","LED ON","LED OFF","LED TEST 1","LED TEST ","led test","GPIO 21"};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++)assert(!pf_led_lab_matches(invalid[i]));
    unsigned on=0,off=0;
    for(unsigned i=0;i<PF_LED_LAB_STEPS;i++){
        assert(pf_led_lab_level(i)==(int)(i%2u));
        if(pf_led_lab_level(i))off++;else on++;
    }
    assert(on==3&&off==3);
    assert(PF_LED_LAB_STEPS*PF_LED_LAB_STEP_MS==1800u);
    assert(pf_led_lab_level(PF_LED_LAB_STEPS)==1);
    assert(pf_led_lab_level(~0u)==1);
    assert(!pf_protected_command_allowed(PF_LED_LAB_COMMAND));
    puts("PASS fixed LED pattern, exact command and protected policy");
    return 0;
}
