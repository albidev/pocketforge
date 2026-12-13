/* Public SDK headers must coexist in one translation unit. */
#include "pf_app.h"
#include "pf_catalog.h"
#include "pf_connected.h"
#include "pf_emulator.h"
#include "pf_game_posix.h"
#include "pf_game_session.h"
#include "pf_gaming_registry.h"
#include "pf_emulator_meta.h"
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
#include "pf_save.h"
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

/* Q30 Gaming Runtime: enum values are explicit and never reused. */
_Static_assert(PF_EMU_REENTRANT == 11 && PF_EMU_MISSING_METADATA == 12 &&
               PF_EMU_STATUS_COUNT == 13, "Q30 registry status ABI");
_Static_assert(PF_EMU_STATE_PROBE_ERROR == 11 && PF_EMU_STATE_COUNT == 12, "Q30 state ABI");
_Static_assert(PF_EMU_ABI_MIPSEL_O32_HF == 2 && PF_EMU_SOURCE_STOCK == 1, "Q30 ABI/source");
_Static_assert(PF_SAVE_IO == 6 && PF_SAVE_STATUS_COUNT == 7, "Q30 save status ABI");
_Static_assert(PF_GAME_RELEASE_FAILED == 15 && PF_GAME_STATUS_COUNT == 16, "Q30 game status ABI");
_Static_assert(PF_GAME_ENV_STRING_MAX == PF_PROCESS_STRING_MAX, "PF_SAVE_DIR fits Q21 strings");
_Static_assert(PF_SAVE_MAX_ROOT == PF_EMULATOR_MAX_ROOT, "save and emulator root bounds");

int main(void)
{
    return 0;
}
