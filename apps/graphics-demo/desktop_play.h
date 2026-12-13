#ifndef PF_DESKTOP_PLAY_H
#define PF_DESKTOP_PLAY_H
#include "pf_launcher.h"
#include <stdio.h>

typedef struct {
    pf_emulator_map map;
    char bytes[PF_EMULATOR_MAX_FILE + 2];
} pf_desktop_emulators;

typedef struct {
    pf_runtime_clock clock;
    void (*delay)(void);
    int (*quit_requested)(void *context);
    void *context;
} pf_desktop_play_loop;

uint64_t pf_desktop_clock(void *context);
void pf_desktop_delay(void);
int pf_desktop_run(int argc, char **argv, pf_runtime_clock clock, void (*delay)(void));

const pf_emulator_map *pf_desktop_load_emulators(pf_desktop_emulators *storage,
                                                 const char *file, FILE *err);
/* save_root NULL launches without a save directory (no PF_SAVE_DIR). */
void pf_desktop_play(pf_launcher *state, const char *emulator_root, const char *rom_root,
                     const char *save_root, FILE *trace, const pf_desktop_play_loop *loop);

#endif
