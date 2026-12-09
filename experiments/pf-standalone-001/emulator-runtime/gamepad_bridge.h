#ifndef PF_EMU_GAMEPAD_BRIDGE_H
#define PF_EMU_GAMEPAD_BRIDGE_H

#include <stdint.h>

uint16_t pf_emu_gamepad_mask(uint32_t native);

int16_t pf_emu_gamepad_state(
    uint16_t mask,
    unsigned port,
    unsigned device,
    unsigned index,
    unsigned id);

#endif
