#ifndef PF_DESKTOP_PLAY_H
#define PF_DESKTOP_PLAY_H
#include "pf_launcher.h"
#include <stdio.h>

typedef struct {
    pf_emulator_map map;
    char bytes[PF_EMULATOR_MAX_FILE + 2];
} pf_desktop_emulators;

const pf_emulator_map *pf_desktop_load_emulators(pf_desktop_emulators *storage,
                                                 const char *file, FILE *err);
void pf_desktop_play(pf_launcher *state, const char *emulator_root, const char *rom_root,
                     FILE *trace);

#endif
