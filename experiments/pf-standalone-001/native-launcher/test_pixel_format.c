#include "pixel_format.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    assert(pf_rgb565(0x000000) == 0x0000);
    assert(pf_rgb565(0xffffff) == 0xffff);
    assert(pf_rgb565(0xff0000) == 0xf800);
    assert(pf_rgb565(0x00ff00) == 0x07e0);
    assert(pf_rgb565(0x0000ff) == 0x001f);
    assert(pf_rgb565(0x808080) == 0x8410);
    assert(pf_rgb565(0xffff00) == 0xffe0);
    assert(pf_rgb565(0x00ffff) == 0x07ff);
    assert(pf_rgb565(0xff00ff) == 0xf81f);

    assert(pf_xrgb8888(0x00000000) == 0x00000000);
    assert(pf_xrgb8888(0x00ffffff) == 0x00ffffff);
    assert(pf_xrgb8888(0xff123456) == 0x00123456);

    puts("[PASS] RGB565: 9/9");
    puts("[PASS] XRGB8888: 3/3");

    return 0;
}
