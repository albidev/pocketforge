#ifndef PF_NATIVE_BACKEND_FBDEV_H
#define PF_NATIVE_BACKEND_FBDEV_H

#include "fb_blit.h"

typedef struct {
    int fd;
    pf_fb_target target;
} pf_fbdev;

int pf_fbdev_open(pf_fbdev *fb, const char *path);
int pf_fbdev_present(pf_fbdev *fb, const pf_surface *surface);
void pf_fbdev_close(pf_fbdev *fb);

#endif
