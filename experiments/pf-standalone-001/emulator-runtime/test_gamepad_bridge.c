#include "gamepad_bridge.h"
#include "libretro.h"

#include <assert.h>
#include <stdio.h>

#define BIT(n) (UINT32_C(1) << (n))

static const unsigned physical[14] = {
    14, 15, 0, 3, 4, 6, 7,
    5, 13, 12, 10, 11, 8, 9
};

int main(void)
{
    assert(pf_emu_gamepad_mask(0) == 0);

    puts("[PASS] Neutral input");

    for (unsigned id = 0; id < 14; ++id) {
        uint16_t mask =
            pf_emu_gamepad_mask(BIT(physical[id]));

        assert(mask == BIT(id));

        assert(pf_emu_gamepad_state(
            mask, 0, RETRO_DEVICE_JOYPAD, 0, id));
    }

    puts("[PASS] All 14 mapped physical buttons");

    for (uint32_t raw = 0; raw < 65536u; ++raw) {
        uint16_t mask = pf_emu_gamepad_mask(raw);

        for (unsigned id = 0; id < 14; ++id) {
            int expected =
                !!(raw & BIT(physical[id]));

            assert(pf_emu_gamepad_state(
                mask, 0, RETRO_DEVICE_JOYPAD,
                0, id) == expected);
        }

        assert(!(mask & 0xc000u));

        assert(pf_emu_gamepad_mask(raw | BIT(16))
               == mask);
    }

    puts("[PASS] All 65536 physical combinations");
    puts("[PASS] FN excluded from all combinations");

    uint16_t mask = pf_emu_gamepad_mask(
        BIT(13) | BIT(14));

    assert(mask ==
        (BIT(RETRO_DEVICE_ID_JOYPAD_A) |
         BIT(RETRO_DEVICE_ID_JOYPAD_B)));

    puts("[PASS] A+B simultaneous input");

    mask = pf_emu_gamepad_mask(
        BIT(4) | BIT(13));

    for (unsigned frame = 0; frame < 120; ++frame) {
        assert(pf_emu_gamepad_state(
            mask, 0, RETRO_DEVICE_JOYPAD, 0,
            RETRO_DEVICE_ID_JOYPAD_UP));

        assert(pf_emu_gamepad_state(
            mask, 0, RETRO_DEVICE_JOYPAD, 0,
            RETRO_DEVICE_ID_JOYPAD_A));
    }

    puts("[PASS] Held D-pad+A across 120 frames");

    assert(pf_emu_gamepad_mask(BIT(0) | BIT(3)) ==
        (BIT(RETRO_DEVICE_ID_JOYPAD_SELECT) |
         BIT(RETRO_DEVICE_ID_JOYPAD_START)));

    puts("[PASS] SELECT and START mapping");

    assert(!pf_emu_gamepad_mask(
        BIT(1) | BIT(2) | BIT(16) | BIT(31)));

    puts("[PASS] Unmapped physical bits ignored");

    assert(!pf_emu_gamepad_state(
        0xffff, 1, RETRO_DEVICE_JOYPAD, 0, 0));

    assert(!pf_emu_gamepad_state(
        0xffff, 0, 0, 0, 0));

    assert(!pf_emu_gamepad_state(
        0xffff, 0, RETRO_DEVICE_JOYPAD, 1, 0));

    assert(!pf_emu_gamepad_state(
        0xffff, 0, RETRO_DEVICE_JOYPAD, 0, 16));

    puts("[PASS] Unsupported input queries rejected");

    return 0;
}
