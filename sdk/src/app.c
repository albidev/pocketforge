#include "pf_app.h"

pf_app_result pf_app_frame(pf_app_runner *runner, const pf_action *action)
{
    if (runner->phase == PF_APP_DISPATCHING) {
        return PF_APP_BUSY;
    }
    if (runner->phase == PF_APP_STOPPED) {
        return PF_APP_EXITED;
    }
    if ((runner->phase == PF_APP_NEW) != (action == 0)) {
        return PF_APP_INVALID;
    }
    if (action && (unsigned)*action >= PF_ACTION_COUNT) {
        return PF_APP_INVALID;
    }

    runner->phase = PF_APP_DISPATCHING;
    if (action) {
        runner->app->handle(runner->state, *action);
    } else {
        runner->app->init(runner->state);
    }
    if (runner->app->exit_requested(runner->state)) {
        runner->phase = PF_APP_STOPPED;
        return PF_APP_EXITED;
    }
    runner->app->draw(runner->state, runner->surface);
    runner->phase = PF_APP_RUNNING;
    return PF_APP_DRAWN;
}
