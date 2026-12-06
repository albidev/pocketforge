#ifndef PF_INPUT_H
#define PF_INPUT_H
/* Logical handheld actions: D-pad, A, B. Adapters map physical keys and buttons to
 * these (desktop: arrows, Enter/Z, Backspace/X). Values are stable. */
typedef enum { PF_UP, PF_DOWN, PF_LEFT, PF_RIGHT, PF_ACCEPT, PF_BACK } pf_action;
#define PF_ACTION_COUNT 6u
/* Lowercase stable name ("up", ..., "back") or "unknown". */
const char *pf_action_name(pf_action action);
#endif
