#include "backend_fbdev.h"

#include <assert.h>
#include <stdio.h>
#include <errno.h>

int main(void)
{
    pf_fbdev fb;

    assert(pf_fbdev_open(
        &fb, "/dev/pf-nonexistent") == -1);

    assert(errno == ENOENT);
    assert(fb.fd == -1);
    assert(fb.target.memory == NULL);

    puts("[PASS] Missing framebuffer");

    assert(pf_fbdev_open(&fb, "/dev/null") == -1);
    assert(fb.fd == -1);
    assert(fb.target.memory == NULL);

    puts("[PASS] Invalid framebuffer device");

    assert(pf_fbdev_present(&fb, NULL) == -1);

    puts("[PASS] Presentation without framebuffer rejected");

    pf_fbdev_close(&fb);
    pf_fbdev_close(&fb);

    puts("[PASS] Idempotent cleanup");

    return 0;
}
