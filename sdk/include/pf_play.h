#ifndef PF_PLAY_H
#define PF_PLAY_H

#include "pf_emulator.h"
#include "pf_gaming_state.h"
#include "pf_process_request.h"
#include "pf_runtime.h"

/* Stable-address caller storage. Only envp and its strings are borrowed after build. */
typedef struct {
    pf_emulator_plan plan;
    pf_process_request request;
} pf_play_plan;

pf_emulator_status pf_play_build(const pf_emulator_map *map, uint32_t system,
                                 pf_emulator_span emulator_root, pf_emulator_span rom_root,
                                 pf_emulator_span relative, char *const *envp, pf_play_plan *play);
pf_gs_outcome pf_play_outcome(pf_runtime_status status, pf_runtime_result result);

#endif
