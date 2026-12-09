#include "backend_fbdev.h"

#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

static int channel(
    struct fb_bitfield field,
    unsigned offset,
    unsigned length)
{
    return field.offset == offset &&
           field.length == length &&
           field.msb_right == 0;
}

static int detect_format(
    const struct fb_var_screeninfo *v,
    pf_fb_format *format)
{
    if (v->grayscale || v->nonstd)
        return -1;

    if (v->bits_per_pixel == 16 &&
        channel(v->red, 11, 5) &&
        channel(v->green, 5, 6) &&
        channel(v->blue, 0, 5) &&
        v->transp.length == 0) {
        *format = PF_FB_RGB565;
        return 0;
    }

    if (v->bits_per_pixel == 32 &&
        channel(v->red, 16, 8) &&
        channel(v->green, 8, 8) &&
        channel(v->blue, 0, 8) &&
        v->transp.length == 0) {
        *format = PF_FB_XRGB8888;
        return 0;
    }

    return -1;
}

int pf_fbdev_close(pf_fbdev *fb)
{
    int saved = 0;

    if (!fb) {
        errno = EINVAL;
        return -1;
    }

    if (fb->target.memory &&
        munmap(fb->target.memory, fb->target.size) < 0)
        saved = errno;

    if (fb->fd >= 0 && close(fb->fd) < 0 && !saved)
        saved = errno;

    memset(fb, 0, sizeof *fb);
    fb->fd = -1;

    if (saved) {
        errno = saved;
        return -1;
    }

    return 0;
}

int pf_fbdev_open(pf_fbdev *fb, const char *path)
{
    struct fb_fix_screeninfo fix = {0};
    struct fb_var_screeninfo var = {0};

    memset(fb, 0, sizeof *fb);
    fb->fd = -1;

    fb->fd = open(path, O_RDWR);

    if (fb->fd < 0)
        return -1;

    if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &fix) < 0 ||
        ioctl(fb->fd, FBIOGET_VSCREENINFO, &var) < 0)
        goto fail;

    if (fix.type != FB_TYPE_PACKED_PIXELS ||
        fix.visual != FB_VISUAL_TRUECOLOR ||
        !fix.smem_len ||
        !fix.line_length ||
        var.xres != 640 ||
        var.yres != 480 ||
        (uint64_t)var.xoffset + var.xres > var.xres_virtual ||
        (uint64_t)var.yoffset + var.yres > var.yres_virtual ||
        detect_format(&var, &fb->target.format)) {
        errno = ENOTSUP;
        goto fail;
    }

    fb->target.size = fix.smem_len;
    fb->target.stride = fix.line_length;
    fb->target.width = var.xres;
    fb->target.height = var.yres;
    fb->target.xoffset = var.xoffset;
    fb->target.yoffset = var.yoffset;

    void *memory = mmap(
        NULL,
        fb->target.size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fb->fd,
        0);

    if (memory == MAP_FAILED)
        goto fail;

    fb->target.memory = memory;

    return 0;

fail:
    {
        int saved = errno;
        pf_fbdev_close(fb);
        errno = saved;
        return -1;
    }
}

int pf_fbdev_present(
    pf_fbdev *fb,
    const pf_surface *surface)
{
    if (fb->fd < 0)
        return -1;

    return pf_fb_blit(&fb->target, surface);
}
