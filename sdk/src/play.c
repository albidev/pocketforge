#include "pf_play.h"
#include <string.h>

pf_emulator_status pf_play_build(const pf_emulator_map *map, uint32_t system,
                                 pf_emulator_span emulator_root, pf_emulator_span rom_root,
                                 pf_emulator_span relative, char *const *envp, pf_play_plan *play)
{
    if (!play) {
        return PF_EMULATOR_INVALID;
    }
    play->request = (pf_process_request){0};
    if (!envp) {
        memset(&play->plan, 0, sizeof play->plan);
        return PF_EMULATOR_INVALID;
    }
    pf_emulator_status status = pf_emulator_build(map, system, emulator_root, rom_root,
                                                  relative, &play->plan);
    if (status == PF_EMULATOR_OK) {
        play->request.executable = play->plan.argv[0];
        play->request.cwd = play->plan.cwd;
        play->request.argv = play->plan.argv;
        play->request.envp = envp;
    }
    return status;
}

pf_gs_outcome pf_play_outcome(pf_runtime_status status, pf_runtime_result result)
{
    if (result == PF_RUNTIME_RESULT_CANCELLED &&
        (status == PF_RUNTIME_ERR_CANCELLED || status == PF_RUNTIME_OK)) {
        return PF_GS_CANCELLED;
    }
    if (status == PF_RUNTIME_OK && result == PF_RUNTIME_RESULT_EXITED) {
        return PF_GS_SUCCESS;
    }
    return PF_GS_FAILED;
}
