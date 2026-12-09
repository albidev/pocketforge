#include "pf_app.h"
#include <stddef.h>

pf_app_result pf_app_frame(pf_app_runner *runner, const pf_action *action)
{
    if (runner->phase == PF_APP_DISPATCHING) {
        return PF_APP_FRAME_BUSY;
    }
    if (runner->phase == PF_APP_STOPPED) {
        return PF_APP_FRAME_EXITED;
    }
    if ((runner->phase == PF_APP_NEW) != (action == 0)) {
        return PF_APP_FRAME_INVALID;
    }
    if (action && (unsigned)*action >= PF_ACTION_COUNT) {
        return PF_APP_FRAME_INVALID;
    }

    runner->phase = PF_APP_DISPATCHING;
    if (action) {
        runner->app->handle(runner->state, *action);
    } else {
        runner->app->init(runner->state);
    }
    if (runner->app->exit_requested(runner->state)) {
        runner->phase = PF_APP_STOPPED;
        return PF_APP_FRAME_EXITED;
    }
    runner->app->draw(runner->state, runner->surface);
    runner->phase = PF_APP_RUNNING;
    return PF_APP_FRAME_DRAWN;
}

pf_app_run_result pf_app_run(pf_app_runner *runner, const pf_app_backend *backend, void *context)
{
    if (runner->phase == PF_APP_DISPATCHING) {
        return PF_APP_RUN_BUSY;
    }
    if (runner->phase == PF_APP_STOPPED) {
        return PF_APP_RUN_EXITED;
    }
    if (runner->phase != PF_APP_NEW) {
        return PF_APP_RUN_INVALID;
    }

    pf_action action;
    pf_app_result frame = pf_app_frame(runner, NULL);
    while (frame == PF_APP_FRAME_DRAWN) {
        runner->phase = PF_APP_DISPATCHING;
        if (backend->present(context, runner->surface)) {
            runner->phase = PF_APP_STOPPED;
            return PF_APP_RUN_PRESENT_ERROR;
        }
        pf_app_input input = backend->next_action(context, &action);
        if (input != PF_APP_INPUT_ACTION) {
            runner->phase = PF_APP_STOPPED;
            return input == PF_APP_INPUT_END ? PF_APP_RUN_INPUT_END : PF_APP_RUN_INPUT_ERROR;
        }
        runner->phase = PF_APP_RUNNING;
        frame = pf_app_frame(runner, &action);
    }
    runner->phase = PF_APP_STOPPED;
    return frame == PF_APP_FRAME_EXITED ? PF_APP_RUN_EXITED : PF_APP_RUN_INVALID;
}
