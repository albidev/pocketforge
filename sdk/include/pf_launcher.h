#ifndef PF_LAUNCHER_H
#define PF_LAUNCHER_H
#include "pf_graphics.h"
#include "pf_catalog.h"
typedef enum { PF_UP, PF_DOWN, PF_LEFT, PF_RIGHT, PF_ACCEPT, PF_BACK } pf_action;
typedef struct { unsigned selected; int opened; pf_catalog *catalog; uint32_t game_index; unsigned platform; uint32_t first[PF_CATALOG_SYSTEM_COUNT], counts[PF_CATALOG_SYSTEM_COUNT]; int indexed; } pf_launcher;
void pf_launcher_input(pf_launcher *state, pf_action action);
void pf_launcher_draw(pf_surface *surface, const pf_launcher *state);
#endif
