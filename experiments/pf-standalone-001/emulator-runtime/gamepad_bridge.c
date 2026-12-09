#include "gamepad_bridge.h"
#include "libretro.h"
#include "native_map.h"

uint16_t pf_emu_gamepad_mask(uint32_t native)
{
    return (uint16_t)pf_effective_digital(
        true, native, 0);
}

int16_t pf_emu_gamepad_state(
    uint16_t mask,
    unsigned port,
    unsigned device,
    unsigned index,
    unsigned id)
{
    if (port != 0 ||
        device != RETRO_DEVICE_JOYPAD ||
        index != 0 || id >= 16)
        return 0;

    return (mask >> id) & 1u;
}
