#ifndef PF_STATUS_TIMING_H
#define PF_STATUS_TIMING_H
#include "pf_connected.h"

/* Observation only, not a monotonic timer or deadline. */
typedef struct { int valid; int64_t sec; int32_t usec; } pf_timing_stamp;
typedef enum { PF_TIMING_NONE, PF_TIMING_UNKNOWN, PF_TIMING_MEASURED, PF_TIMING_OVER_LIMIT } pf_timing_result;
typedef struct {
    pf_timing_result result;
    unsigned ms;
    pf_usb_state closed;
} pf_status_timing;

pf_status_timing pf_status_timing_measure(pf_timing_stamp start,pf_timing_stamp end,pf_usb_state closed);
void pf_status_timing_draw(pf_surface *,const pf_status_timing *);
#endif
