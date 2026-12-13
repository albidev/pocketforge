/* Q30 host POSIX backend for pf_game_session (docs/contracts/GAMING_RUNTIME.md). */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_game_posix.h"
#include "pf_storage.h"
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

pf_emu_probe_result pf_game_posix_probe(void *context, pf_emu_role role, const char *root,
                                        pf_emulator_span relative)
{
    (void)context;
    static char path[PF_STORAGE_MAX_PATH];
    struct stat info;
    if (!root || !relative.data) {
        return PF_EMU_PROBE_ERROR;
    }
    pf_storage_status joined = pf_storage_join(root, relative.data, relative.length, path,
                                               sizeof path);
    if (joined == PF_STORAGE_INVALID) {
        return PF_EMU_PROBE_NOT_REGULAR; /* symlink hop, wrong type or unusable path */
    }
    if (joined != PF_STORAGE_OK) {
        return PF_EMU_PROBE_MISSING; /* root missing or unreadable */
    }
    if (stat(path, &info) != 0) {
        return errno == ENOENT || errno == ENOTDIR ? PF_EMU_PROBE_MISSING : PF_EMU_PROBE_ERROR;
    }
    if (!S_ISREG(info.st_mode)) {
        return PF_EMU_PROBE_NOT_REGULAR;
    }
    if (role == PF_EMU_ROLE_EXECUTABLE && access(path, X_OK) != 0) {
        return errno == EACCES ? PF_EMU_PROBE_NOT_EXECUTABLE : PF_EMU_PROBE_ERROR;
    }
    return PF_EMU_PROBE_REGULAR;
}

static pf_emu_probe_result rom(void *context, const char *rom_root, pf_emulator_span relative)
{
    return pf_game_posix_probe(context, PF_EMU_ROLE_ROM, rom_root, relative);
}

static pf_save_status assess(void *context, const char *save_root, const char *relative,
                             pf_save_presence *presence, pf_save_inventory *inventory)
{
    (void)context;
    return pf_save_assess(save_root, relative, presence, inventory);
}

static pf_save_status prepare(void *context, const char *save_root, const char *relative,
                              unsigned *created)
{
    (void)context;
    return pf_save_prepare(save_root, relative, created);
}

static void bind(void *context, pf_runtime *runtime, const pf_process_request *request,
                 pf_runtime_clock clock, void *clock_context, uint64_t timeout_ms)
{
    pf_game_posix *posix = context;
    pf_process_runtime_init(runtime, &posix->process, request, clock, clock_context,
                            timeout_ms);
}

void pf_game_posix_host(pf_game_posix *posix, pf_game_host *host)
{
    if (!host) {
        return;
    }
    memset(host, 0, sizeof *host);
    if (!posix) {
        return;
    }
    host->rom = rom;
    host->save_assess = assess;
    host->save_prepare = prepare;
    host->bind_runtime = bind;
    host->context = posix;
}
