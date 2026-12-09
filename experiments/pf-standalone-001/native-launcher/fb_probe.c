#include <linux/fb.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    struct fb_fix_screeninfo fix = {0};
    struct fb_var_screeninfo var = {0};

    int fd = open("/dev/fb0", O_RDONLY);

    if (fd < 0) {
        perror("open framebuffer");
        return 1;
    }

    if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) < 0 ||
        ioctl(fd, FBIOGET_VSCREENINFO, &var) < 0) {
        perror("framebuffer query");
        close(fd);
        return 2;
    }

    printf("Driver: %.16s\n", fix.id);
    printf("Visible: %ux%u\n", var.xres, var.yres);
    printf("Virtual: %ux%u\n",
           var.xres_virtual, var.yres_virtual);
    printf("Offset: %u,%u\n",
           var.xoffset, var.yoffset);
    printf("Bits per pixel: %u\n", var.bits_per_pixel);
    printf("Stride: %u bytes\n", fix.line_length);
    printf("Memory: %u bytes\n", fix.smem_len);
    printf("Type: %u\n", fix.type);
    printf("Visual: %u\n", fix.visual);

    printf("Red: offset=%u length=%u msb_right=%u\n",
           var.red.offset, var.red.length,
           var.red.msb_right);

    printf("Green: offset=%u length=%u msb_right=%u\n",
           var.green.offset, var.green.length,
           var.green.msb_right);

    printf("Blue: offset=%u length=%u msb_right=%u\n",
           var.blue.offset, var.blue.length,
           var.blue.msb_right);

    printf("Alpha: offset=%u length=%u msb_right=%u\n",
           var.transp.offset, var.transp.length,
           var.transp.msb_right);

    close(fd);
    return 0;
}
