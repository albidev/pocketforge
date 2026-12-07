#ifndef PF_INPUT_H
#define PF_INPUT_H
/* Logical handheld actions: D-pad, A/B, Y search, L1/R1 paging. Adapters map
 * physical keys/buttons; values 0..5 remain stable and additions are appended. */
typedef enum {
    PF_UP, PF_DOWN, PF_LEFT, PF_RIGHT, PF_ACCEPT, PF_BACK,
    PF_SEARCH, PF_PAGE_PREV, PF_PAGE_NEXT
} pf_action;
#define PF_ACTION_COUNT 9u
/* Lowercase stable name ("up", ..., "back") or "unknown". */
const char *pf_action_name(pf_action action);
#endif
