#ifndef PF_QR_H
#define PF_QR_H
#include "pf_graphics.h"
/* Draw a bounded QR in a square region, including four-module quiet zone. */
int pf_qr_draw(pf_surface *s,int x,int y,int side,const char *text);
#endif
