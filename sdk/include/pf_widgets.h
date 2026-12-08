#ifndef PF_WIDGETS_H
#define PF_WIDGETS_H
#include <stdint.h>
#include "pf_graphics.h"
#include "pf_input.h"
#include "pf_theme.h"
/* Shared widgets for every mode, drawn with pf_theme.h tokens at the reference
 * layout of docs/UI_DESIGN.md. All functions are stateless and clip to the surface. */

/* Filled rectangle with circular corners; radius is clamped to [0, min(w,h)/2]. */
void pf_round_rect(pf_surface *s, int x, int y, int w, int h, int radius, uint32_t rgb);
/* Brand header (y=20-56): badge, POCKETFORGE, tagline in the brand color, and a
 * status pill at the right showing status (e.g. "DESKTOP"). */
void pf_header(pf_surface *s, const char *status);
/* Footer: divider, A badge + a_label (accent when enabled, muted when disabled),
 * B BACK, and an optional right-aligned reason explaining a disabled A. */
void pf_footer(pf_surface *s, const char *a_label, int a_enabled, uint32_t accent,
               const char *reason);

/* Same footer with a caller-supplied B action label. */
void pf_footer_actions(pf_surface *s, const char *a_label, int a_enabled, uint32_t accent,
                       const char *b_label, const char *reason);

/* Vertical list of PF_LIST_PAGE_ROWS rows per page. */
/* y of the row in page slot 0..PF_LIST_PAGE_ROWS-1. */
int pf_list_row_y(unsigned slot);
/* Row background (592 x 38, focus surface when focused); returns its y. */
int pf_list_row(pf_surface *s, unsigned slot, int focused);
/* Paging hint under the list: mapping on the left, "PAGE n OF m" right-aligned.
 * The indicator is drawn only when the list spans multiple pages. */
void pf_list_hint(pf_surface *s, uint32_t index, uint32_t count, const char *empty_label);
void pf_list_page_indicator(pf_surface *s, uint32_t index, uint32_t count);
void pf_list_hint_text(pf_surface *surface, uint32_t index, uint32_t count, const char *empty_label,
                       const char *hint);
void pf_list_indicator_accent(pf_surface *surface, uint32_t index, uint32_t count, uint32_t accent);
/* Move a page toward direction (-1 or +1), retaining the row slot when possible. */
uint32_t pf_list_page_move(uint32_t index, uint32_t count, int direction);
/* First index of the page that contains index. */
uint32_t pf_list_page_start(uint32_t index);
/* Moves *index within [0, count) for UP/DOWN (one row) and LEFT/RIGHT (one page,
 * clamped). Returns 1 if the action is a list movement (even at a boundary), 0 for
 * ACCEPT/BACK or when count is 0. */
int pf_list_move(uint32_t *index, uint32_t count, pf_action action);
#endif
