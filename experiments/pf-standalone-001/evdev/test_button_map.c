#include "button_map.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    pf_ev_binding map[] = {
        {100, 1u},
        {101, 2u},
        {102, 4u}
    };

    assert(pf_ev_map_validate(map, 3, 7));
    puts("[PASS] Valid button mapping");

    assert(!pf_ev_map_validate(NULL, 3, 7));
    assert(!pf_ev_map_validate(map, 0, 7));
    assert(!pf_ev_map_validate(map, 33, 7));
    assert(!pf_ev_map_validate(map, 3, 0));
    puts("[PASS] Invalid map arguments");

    map[1].code = 100;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].code = 101;
    puts("[PASS] Duplicate keycode rejected");

    map[1].mask = 1;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].mask = 2;
    puts("[PASS] Duplicate target rejected");

    map[1].mask = 0;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].mask = 3;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].mask = 2;
    puts("[PASS] Invalid bitmask rejected");

    assert(!pf_ev_map_validate(map, 3, 3));
    puts("[PASS] Unsupported target rejected");

    map[1].code = 0;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].code = 0x300;
    assert(!pf_ev_map_validate(map, 3, 7));
    map[1].code = 0x2ff;
    assert(pf_ev_map_validate(map, 3, 7));
    puts("[PASS] Keycode boundaries");

    puts("[PASS] EV04 mapping regression 7/7");
    return 0;
}
