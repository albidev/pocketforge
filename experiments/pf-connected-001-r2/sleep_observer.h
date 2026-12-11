#ifndef PF_SLEEP_OBSERVER_H
#define PF_SLEEP_OBSERVER_H
#include <stdint.h>
#include <stdbool.h>

/* Experimental observation only. A clear flag is not an awake/foreground
 * guarantee. Caller owns the mapping; zero-initialize before first use. */
typedef struct { const volatile uint32_t *word; } pf_sleep_observer;
typedef enum { PF_SLEEP_UNKNOWN, PF_SLEEP_FLAG_CLEAR, PF_SLEEP_FLAG_SET } pf_sleep_flag;
bool pf_sleep_observer_attach(pf_sleep_observer *,const char *path);
pf_sleep_flag pf_sleep_observer_sample(const pf_sleep_observer *);
bool pf_sleep_observer_detach(pf_sleep_observer *);
#endif
