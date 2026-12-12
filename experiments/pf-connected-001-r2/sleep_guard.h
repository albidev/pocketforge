#ifndef PF_SLEEP_GUARD_H
#define PF_SLEEP_GUARD_H
#include "sleep_observer.h"
#include <pthread.h>

typedef struct {
    pf_sleep_flag flag;
    bool interrupted;
} pf_sleep_guard_sample;
typedef struct {
    pf_sleep_observer observer;
    pthread_t thread;
    pthread_mutex_t lock;
    bool running,stop;
    pf_sleep_guard_sample sample;
} pf_sleep_guard;
/* Owner-managed lifetime. A CLEAR sample is not positive awake proof.
 * Interruption stays latched until the owner consumes it, even after wake. */
bool pf_sleep_guard_start(pf_sleep_guard *,const char *path);
void pf_sleep_guard_stop(pf_sleep_guard *);
pf_sleep_guard_sample pf_sleep_guard_observe(pf_sleep_guard *,bool consume);
#endif
