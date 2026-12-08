#ifndef PF_APP_H
#define PF_APP_H

#include "pf_graphics.h"
#include "pf_input.h"

typedef struct {
    void (*init)(void *state);
    void (*handle)(void *state, pf_action action);
    void (*draw)(void *state, pf_surface *surface);
    int (*exit_requested)(void *state);
} pf_app;

typedef enum {
    PF_APP_NEW, PF_APP_DISPATCHING, PF_APP_RUNNING, PF_APP_STOPPED
} pf_app_phase;

typedef struct {
    const pf_app *app;
    void *state;
    pf_surface *surface;
    pf_app_phase phase;
} pf_app_runner;

typedef enum {
    PF_APP_DRAWN, PF_APP_EXITED, PF_APP_INVALID, PF_APP_BUSY
} pf_app_result;

/* Bind all callbacks and caller-owned storage with phase NEW. Pass NULL once to start,
 * then one logical action per call. Present only DRAWN frames. See docs/contracts/APP.md. */
pf_app_result pf_app_frame(pf_app_runner *runner, const pf_action *action);

#endif
