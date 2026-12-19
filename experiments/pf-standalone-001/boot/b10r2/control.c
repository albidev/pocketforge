/* Offline control for the stock Quit freeze. No ELF, file or signal operations. */
#ifndef B10_R2
#error "compile the R2 control separately"
#endif
#include "probe.h"
#include <unistd.h>

const char *b10_label(enum b10_state state)
{
    switch (state) {
    case B10_READY: return "READY";
    case B10_WAIT: return "WAITING";
    case B10_SIMULATED: return "SIMULATED";
    default: return "INVALID";
    }
}

void b10_reset(b10_probe *p)
{
    *p = (b10_probe){.parent = getpid(), .code = -1};
}

void b10_start(b10_probe *p)
{
    if (p->pending || p->state != B10_READY || p->runs) return;
    ++p->runs;
    p->pending = true;
    p->state = B10_WAIT;
}

void b10_poll(b10_probe *p)
{
    /* Keep the same WAITING -> result redraw on the next retro_run. */
    if (!p->pending || p->state != B10_WAIT) return;
    p->pending = false;
    p->state = B10_SIMULATED;
}

void b10_finish(b10_probe *p)
{
    p->pending = false;
}
