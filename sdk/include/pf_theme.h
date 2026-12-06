#ifndef PF_THEME_H
#define PF_THEME_H
#include <stdint.h>
/* Design tokens and reference layout from docs/UI_DESIGN.md. Every screen uses these;
 * do not hard-code colors or layout coordinates elsewhere in the SDK. Colors are
 * 0x00RRGGBB like pf_surface pixels. */
#define PF_COLOR_BG          0x101713u /* Background */
#define PF_COLOR_SURFACE     0x1a2420u /* Surface */
#define PF_COLOR_FOCUS       0x20392bu /* Focus surface */
#define PF_COLOR_BORDER      0x34463bu /* Border */
#define PF_COLOR_ICON        0x26372eu /* Icon surface */
#define PF_COLOR_TEXT        0xf1f5f2u /* Primary text */
#define PF_COLOR_MUTED       0x91aa9au /* Secondary text */
#define PF_COLOR_GAMING      0x71f5a1u /* Gaming / brand */
#define PF_COLOR_APPLICATIONS 0x83baffu
#define PF_COLOR_DEVELOPER   0xc4a0ffu
#define PF_COLOR_CONNECTED   0xf4c77cu

/* Modes in home order; also the index of their accent. */
typedef enum { PF_MODE_GAMING, PF_MODE_APPLICATIONS, PF_MODE_DEVELOPER, PF_MODE_CONNECTED } pf_mode;
#define PF_MODE_COUNT 4u
/* Mode accent color; out-of-range modes get the brand color. */
uint32_t pf_mode_accent(unsigned mode);

/* Logical surface and reference layout (pixels). */
#define PF_SCREEN_W        640
#define PF_SCREEN_H        480
#define PF_MARGIN          24
#define PF_CONTENT_W       (PF_SCREEN_W - 2 * PF_MARGIN) /* 592 */
#define PF_HEADER_Y        20
#define PF_CONTENT_Y       80
#define PF_LIST_TITLE_Y    82   /* scale-3 screen title in list screens */
#define PF_LIST_Y          120  /* first list row */
#define PF_LIST_ROW_H      38
#define PF_LIST_PITCH      42
#define PF_LIST_PAGE_ROWS  7u
#define PF_LIST_HINT_Y     418  /* scale-1 paging hint under the list */
#define PF_FOOTER_RULE_Y   430
#define PF_FOOTER_Y        441  /* control badges, 24 px tall */
#endif
