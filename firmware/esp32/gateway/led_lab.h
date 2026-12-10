#ifndef PF_LED_LAB_H
#define PF_LED_LAB_H
#include <string.h>
/* Board-specific, fixed diagnostic. No configurable GPIO or duration. */
#define PF_LED_LAB_COMMAND "LED TEST"
#define PF_LED_LAB_STEPS 6u
#define PF_LED_LAB_STEP_MS 300u
static inline int pf_led_lab_matches(const char *cmd){
    return cmd && !strcmp(cmd,PF_LED_LAB_COMMAND);
}
static inline int pf_led_lab_level(unsigned step){
    /* XIAO ESP32-S3 user LED is active-low; idle and out-of-range are OFF. */
    return step<PF_LED_LAB_STEPS && step%2u==0 ? 0 : 1;
}
#endif
