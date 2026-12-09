#ifndef PF_KEYBOARD_H
#define PF_KEYBOARD_H
#include "pf_input.h"
#include "pf_graphics.h"
#define PF_KEYBOARD_MAX 63u
typedef struct { char value[64]; unsigned length, focus, layout, limit; int secret, reveal, result; } pf_keyboard;
void pf_keyboard_init(pf_keyboard *k,unsigned limit,int secret);
void pf_keyboard_input(pf_keyboard *k,pf_action action);
int pf_keyboard_insert(pf_keyboard *k,unsigned char ch);
const unsigned char *pf_keyboard_glyph(unsigned char ch);
void pf_keyboard_draw(pf_surface *s,const pf_keyboard *k);
void pf_keyboard_clear(pf_keyboard *k);
#endif
