#ifndef PF_SAMPLE_H
#define PF_SAMPLE_H

#include "pf_app.h"

enum { SAMPLE_PLAYERS = 3 };
typedef struct {
    uint32_t selected;
    uint32_t scores[SAMPLE_PLAYERS];
    int exiting;
} sample_state;

extern const pf_app sample_app;

#endif
