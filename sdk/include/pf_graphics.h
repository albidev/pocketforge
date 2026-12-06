#ifndef PF_GRAPHICS_H
#define PF_GRAPHICS_H
#include <stdint.h>
typedef struct { uint32_t *pixels; int width, height, stride; } pf_surface;
/* Pixels are 0x00RRGGBB; stride is in pixels. Caller owns storage. */
void pf_clear(pf_surface *s, uint32_t rgb);
void pf_rect(pf_surface *s, int x, int y, int w, int h, uint32_t rgb);
void pf_hello_scene(pf_surface *s);
/* FNV-1a 32 over width x height pixels (stride padding excluded), each pixel as
 * 4 little-endian bytes of 0x00RRGGBB. Deterministic across hosts; 0 for NULL. */
uint32_t pf_surface_hash(const pf_surface *s);
#endif
