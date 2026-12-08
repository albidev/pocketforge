#include "launcher_view.h"

/* Keep the normalized snapshot and the renderer's text buffers in separate stack frames. */
void pf_launcher_draw(pf_surface *surface, const pf_launcher *state)
{
    if (!state || state->selected > 3) {
        return;
    }
    pf_launcher copy = *state;
    pf_launcher_normalize(&copy);
    pf_launcher_draw_normalized(surface, &copy);
}
