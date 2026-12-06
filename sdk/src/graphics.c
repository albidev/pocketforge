#include "pf_graphics.h"
#include <stddef.h>
void pf_rect(pf_surface *s, int x, int y, int w, int h, uint32_t rgb) {
    if (!s || !s->pixels || s->width <= 0 || s->height <= 0 ||
        s->stride < s->width || w <= 0 || h <= 0) return;
    int64_t x0=x, y0=y, x1=(int64_t)x+w, y1=(int64_t)y+h;
    if (x0<0) x0=0;
    if (y0<0) y0=0;
    if (x1>s->width) x1=s->width;
    if (y1>s->height) y1=s->height;
    for (int64_t j=y0;j<y1;j++)
        for (int64_t i=x0;i<x1;i++)
            s->pixels[(size_t)j*s->stride+(size_t)i]=rgb & 0xffffffu;
}
void pf_clear(pf_surface *s, uint32_t rgb) {
    if (s) pf_rect(s,0,0,s->width,s->height,rgb);
}
uint32_t pf_surface_hash(const pf_surface *s) {
    uint32_t h=2166136261u;
    if (!s || !s->pixels || s->width <= 0 || s->height <= 0 || s->stride < s->width) return 0;
    for (int y=0;y<s->height;y++)
        for (int x=0;x<s->width;x++) {
            uint32_t p=s->pixels[(size_t)y*s->stride+(size_t)x];
            for (int b=0;b<4;b++) { h^=(p>>(8*b))&0xffu; h*=16777619u; }
        }
    return h;
}
void pf_hello_scene(pf_surface *s) {
    pf_clear(s,0x101713);
    pf_rect(s,24,24,592,432,0x18241e);
    pf_rect(s,24,24,592,4,0x71f5a1);
    pf_rect(s,280,85,80,80,0x173c28);
    pf_rect(s,298,110,8,32,0x71f5a1);
    pf_rect(s,306,110,22,8,0x71f5a1);
    pf_rect(s,306,124,16,8,0x71f5a1);
    pf_rect(s,105,278,430,110,0x31463a);
    for (int i=0;i<4;i++) pf_rect(s,124,292+i*22,392,5,0x71f5a1);
}
