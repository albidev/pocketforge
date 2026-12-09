#ifndef PF_NATIVE_BACKEND_INPUT_H
#define PF_NATIVE_BACKEND_INPUT_H

#include "pf_input.h"
#include "input_ipc.h"
#include "controls.h"

typedef struct {
    struct pf_input_ipc ipc;
    struct pf_nav nav;
} pf_native_input;

typedef enum {
    PF_NATIVE_INPUT_ERROR = -1,
    PF_NATIVE_INPUT_IDLE = 0,
    PF_NATIVE_INPUT_ACTION = 1
} pf_native_input_result;

int pf_native_input_open(
    pf_native_input *input,
    const char *path);

pf_native_input_result pf_native_input_poll(
    pf_native_input *input,
    pf_action *action);

int pf_native_input_close(
    pf_native_input *input);

#endif
