#ifndef PF_TEXT_H
#define PF_TEXT_H
#include <stdint.h>
#include "pf_graphics.h"
/* Original 5x7 bitmap font. A glyph is 7 rows of 5 bits (16 = leftmost column).
 * Coverage: A-Z (a-z drawn uppercase), 0-9, space and .,-':!?()&/+ ; every other
 * code point draws a visible box (never silently omitted). One cell is
 * PF_TEXT_ADVANCE * scale pixels wide, glyphs are 7 * scale pixels tall. */
#define PF_GLYPH_W 5
#define PF_GLYPH_H 7
#define PF_TEXT_ADVANCE 6
#define PF_TEXT_ELLIPSIS "..."
#define PF_TEXT_MAX_SCALE 16 /* larger or non-positive scales draw nothing */

/* Decodes one UTF-8 code point from *text and advances it. Malformed input (bad lead
 * or continuation byte, overlong form, surrogate, > U+10FFFF, truncation) yields
 * U+FFFD and advances one byte; never reads past the terminating NUL. */
uint32_t pf_utf8_next(const char **text);
/* Glyph rows for a code point; NULL for space. */
const unsigned char *pf_text_glyph(uint32_t cp);
/* Returns 1 when cp has no glyph of its own and draws the fallback box. */
int pf_text_is_fallback(uint32_t cp);
/* Number of cells (code points) in a NUL-terminated UTF-8 string. */
unsigned pf_text_cells(const char *text);
void pf_text_draw(pf_surface *s, int x, int y, const char *text, int scale, uint32_t rgb);
/* Draws at most max_cells cells; longer text ends with "..." inside the limit (fewer
 * dots when max_cells < 3, nothing when 0). All drawing functions accept any int
 * position and clip to the surface. */
void pf_text_draw_fit(pf_surface *s, int x, int y, const char *text, int scale, uint32_t rgb,
                      unsigned max_cells);
/* Right-aligned: the last cell's advance ends at right_edge. */
void pf_text_draw_right(pf_surface *s, int right_edge, int y, const char *text, int scale,
                        uint32_t rgb);
#endif
