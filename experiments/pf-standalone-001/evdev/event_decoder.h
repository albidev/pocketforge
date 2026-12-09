#ifndef PF_EVENT_DECODER_H
#define PF_EVENT_DECODER_H

#include <stdint.h>

enum {
    PF_EV_SYN = 0,
    PF_EV_KEY = 1,
    PF_SYN_REPORT = 0,
    PF_SYN_DROPPED = 3
};

typedef enum {
    PF_EV_IDLE = 0,
    PF_EV_FRAME = 1,
    PF_EV_RESYNC = 2,
    PF_EV_ERROR = -1
} pf_ev_result;

typedef struct {
    uint16_t code;
    uint32_t mask;
} pf_ev_binding;

typedef struct {
    uint32_t pending;
    uint32_t committed;
    int dropped;
} pf_ev_decoder;

pf_ev_result pf_ev_feed(
    pf_ev_decoder *decoder,
    const pf_ev_binding *bindings,
    unsigned count,
    uint16_t type,
    uint16_t code,
    int32_t value);

void pf_ev_resync(
    pf_ev_decoder *decoder,
    uint32_t state);

#endif
