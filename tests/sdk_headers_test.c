/* Public SDK headers must coexist in one translation unit. */
#include "pf_app.h"
#include "pf_catalog.h"
#include "pf_connected.h"
#include "pf_emulator.h"
#include "pf_gaming_state.h"
#include "pf_graphics.h"
#include "pf_input.h"
#include "pf_keyboard.h"
#include "pf_launcher.h"
#include "pf_metadata.h"
#include "pf_owner_key.h"
#include "pf_play.h"
#include "pf_process.h"
#include "pf_process_request.h"
#include "pf_qr.h"
#include "pf_registry.h"
#include "pf_runtime.h"
#include "pf_storage.h"
#include "pf_text.h"
#include "pf_theme.h"
#include "pf_transport.h"
#include "pf_widgets.h"

_Static_assert(PF_APP_FRAME_DRAWN == 0, "DRAWN ABI");
_Static_assert(PF_APP_FRAME_EXITED == 1, "EXITED ABI");
_Static_assert(PF_APP_FRAME_INVALID == 2, "INVALID ABI");
_Static_assert(PF_APP_FRAME_BUSY == 3, "BUSY ABI");
_Static_assert(PF_APP_INVALID == 3, "Registry ABI");

int main(void)
{
    return 0;
}
