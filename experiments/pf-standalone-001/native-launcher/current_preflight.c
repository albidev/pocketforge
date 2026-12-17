/* Current SDK hardware capability preflight. Read-only; no ownership claim. */
#define _POSIX_C_SOURCE 200809L
#include "linux_evdev.h"

#include <linux/fb.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

/* Candidate mapping used by the independent evdev simulation. Capability
 * support does not establish physical button identity or exclusive access. */
static const pf_ev_binding bindings[] = {
    {BTN_DPAD_UP, 1u << 4}, {BTN_DPAD_DOWN, 1u << 6},
    {BTN_DPAD_LEFT, 1u << 7}, {BTN_DPAD_RIGHT, 1u << 5},
    {BTN_SOUTH, 1u << 13}, {BTN_EAST, 1u << 14},
    {BTN_NORTH, 1u << 15}, {BTN_TL, 1u << 10},
    {BTN_TR, 1u << 11}
};

static int channel(struct fb_bitfield f, unsigned offset, unsigned length)
{
    return f.offset == offset && f.length == length && !f.msb_right;
}

/* Mirror the historical fbdev adapter's supported geometry, then check
 * the complete visible byte range as the blitter does. No mmap or mode set. */
static int compatible(const struct fb_fix_screeninfo *f,
                      const struct fb_var_screeninfo *v)
{
    unsigned bpp;
    if (f->type != FB_TYPE_PACKED_PIXELS ||
        f->visual != FB_VISUAL_TRUECOLOR ||
        !f->smem_len || !f->line_length || v->grayscale || v->nonstd ||
        v->xres != 640 || v->yres != 480 || v->transp.length ||
        (uint64_t)v->xoffset + v->xres > v->xres_virtual ||
        (uint64_t)v->yoffset + v->yres > v->yres_virtual)
        return 0;
    if (v->bits_per_pixel == 16 && channel(v->red, 11, 5) &&
        channel(v->green, 5, 6) && channel(v->blue, 0, 5))
        bpp = 2;
    else if (v->bits_per_pixel == 32 && channel(v->red, 16, 8) &&
             channel(v->green, 8, 8) && channel(v->blue, 0, 8))
        bpp = 4;
    else
        return 0;

    uint64_t row = ((uint64_t)v->xoffset + v->xres) * bpp;
    uint64_t last = (uint64_t)v->yoffset + v->yres - 1;
    return row <= f->line_length && row <= f->smem_len &&
           last <= (f->smem_len - row) / f->line_length;
}

static int check(void)
{
    struct fb_fix_screeninfo f = {
        .type = FB_TYPE_PACKED_PIXELS, .visual = FB_VISUAL_TRUECOLOR,
        .line_length = 1280, .smem_len = 1280 * 480
    };
    struct fb_var_screeninfo v = {
        .xres = 640, .yres = 480, .xres_virtual = 640,
        .yres_virtual = 480, .bits_per_pixel = 16,
        .red = {11, 5, 0}, .green = {5, 6, 0}, .blue = {0, 5, 0}
    };
    if (!compatible(&f, &v)) return 1;
    --f.smem_len;
    if (compatible(&f, &v)) return 1;
    ++f.smem_len;
    --f.line_length;
    if (compatible(&f, &v)) return 1;
    ++f.line_length;
    v.xoffset = 1;
    if (compatible(&f, &v)) return 1;
    v.xoffset = 0;
    v.red.msb_right = 1;
    if (compatible(&f, &v)) return 1;
    v.red.msb_right = 0;
    v.transp.length = 1;
    if (compatible(&f, &v)) return 1;
    v.transp.length = 0;
    v.bits_per_pixel = 32;
    v.red = (struct fb_bitfield){16, 8, 0};
    v.green = (struct fb_bitfield){8, 8, 0};
    v.blue = (struct fb_bitfield){0, 8, 0};
    f.line_length = 2560;
    f.smem_len = 2560 * 480;
    if (!compatible(&f, &v)) return 1;
    /* Valid padded virtual surface with nonzero visible offset. */
    v.xres_virtual = 672; v.yres_virtual = 482;
    v.xoffset = 16; v.yoffset = 2;
    f.line_length = 672 * 4; f.smem_len = 672 * 4 * 482;
    if (!compatible(&f, &v)) return 1;
    f.smem_len = 1;
    if (compatible(&f, &v)) return 1;
    if (!pf_ev_map_validate(bindings,
                            sizeof bindings / sizeof bindings[0],
                            UINT32_C(0x1fff9))) return 1;
    puts("[PASS] Read-only preflight synthetic geometry and mapping");
    puts("[GATED] Physical device ownership and startup");
    return 0;
}

static int probe_fb(const char *path)
{
    struct fb_fix_screeninfo f = {0};
    struct fb_var_screeninfo v = {0};
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        perror("Framebuffer open");
        return 0;
    }
    int ok = 0;
    if (ioctl(fd, FBIOGET_FSCREENINFO, &f) ||
        ioctl(fd, FBIOGET_VSCREENINFO, &v)) {
        perror("Framebuffer query");
    } else {
        printf("Framebuffer: %ux%u, %u bpp, stride %u, offset %u,%u\n",
               v.xres, v.yres, v.bits_per_pixel, f.line_length,
               v.xoffset, v.yoffset);
        ok = compatible(&f, &v);
    }
    if (close(fd)) {
        perror("Framebuffer close");
        ok = 0;
    }
    return ok;
}

static int probe_input(const char *path)
{
    pf_linux_evdev input = PF_LINUX_EVDEV_INIT;
    if (pf_linux_evdev_open(&input, path, bindings,
                            sizeof bindings / sizeof bindings[0])) {
        perror("Evdev capability query");
        return 0;
    }
    if (pf_linux_evdev_close(&input)) {
        perror("Evdev close");
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--check"))
        return check();
    if (argc != 4 || strcmp(argv[1], "--probe") ||
        argv[2][0] != '/' || argv[3][0] != '/') {
        fputs("Usage: native-current-preflight --check | --probe FB_PATH EVENT_PATH\n",
              stderr);
        return 2;
    }
    int fb = probe_fb(argv[2]);
    int input = probe_input(argv[3]);
    printf("Framebuffer compatibility: %s\n", fb ? "PASS" : "FAIL");
    printf("Evdev candidate key capabilities: %s\n", input ? "PASS" : "FAIL");
    puts("[GATED] Ownership, physical mapping and interactive execution");
    return fb && input ? 0 : 1;
}
