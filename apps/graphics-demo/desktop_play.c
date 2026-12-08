#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "desktop_play.h"
#include "pf_play.h"
#include "pf_process.h"
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static pf_emulator_status read_map(pf_desktop_emulators *storage, FILE *input)
{
    char *bytes = storage->bytes;
    size_t size = fread(bytes, 1, PF_EMULATOR_MAX_FILE + 1, input);
    if (size <= PF_EMULATOR_MAX_FILE || memchr(bytes, '\n', size)) {
        return pf_emulator_parse(&storage->map, bytes, size);
    }

    /* Ask Q20 if this unfinished line could be a valid future version. Only its
     * remaining digits and line ending matter. Never buffer an unbounded line. */
    bytes[size] = '\n';
    pf_emulator_status status = pf_emulator_parse(&storage->map, bytes, size + 1);
    if (status != PF_EMULATOR_UNSUPPORTED) {
        return PF_EMULATOR_CORRUPT;
    }
    int ch = fgetc(input);
    if (bytes[size - 1] != '\r') {
        while (ch >= '0' && ch <= '9') {
            ch = fgetc(input);
        }
        if (ch == '\r') {
            ch = fgetc(input);
        }
    }
    return ch == '\n' ? status : PF_EMULATOR_CORRUPT;
}

const pf_emulator_map *pf_desktop_load_emulators(pf_desktop_emulators *storage,
                                                 const char *file, FILE *err)
{
    static const char *const names[] = {
        "OK", "CORRUPT", "UNSUPPORTED", "NO_ADAPTER", "INVALID", "LIMIT",
        "UNKNOWN_SYSTEM", "DUPLICATE"
    };
    if (!file) {
        return NULL;
    }
    const char *failure = "IO";
    FILE *input = fopen(file, "rb");
    if (input) {
        pf_emulator_status status = read_map(storage, input);
        int failed = ferror(input);
        if (!fclose(input) && !failed) {
            if (status == PF_EMULATOR_OK) {
                return &storage->map;
            }
            failure = names[status];
        }
    }
    fprintf(err, "Emulator map %s (%s)\n", failure, file);
    return NULL;
}

static uint64_t milliseconds(void *context)
{
    (void)context;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static pf_emulator_span span(const char *text)
{
    return (pf_emulator_span){text, text ? strlen(text) : 0};
}

/* Q07 checks every existing hop below the chosen root. The host owns the tree during launch. */
static int regular_input(const char *root, pf_emulator_span relative)
{
    static char path[PF_STORAGE_MAX_PATH];
    struct stat info;
    return pf_storage_join(root, relative.data, relative.length, path, sizeof path) == PF_STORAGE_OK
        && stat(path, &info) == 0 && S_ISREG(info.st_mode);
}

static int inputs_available(const pf_emulator_entry *entry, const char *emulator_root,
                            const char *rom_root, pf_emulator_span relative)
{
    return regular_input(rom_root, relative) && regular_input(emulator_root, entry->executable)
        && (!entry->core.length || regular_input(emulator_root, entry->core));
}

void pf_desktop_play(pf_launcher *state, const char *emulator_root, const char *rom_root,
                     FILE *trace)
{
    static const char *const statuses[] = {
        "OK", "ARGUMENT", "BUSY", "ADAPTER", "RESOURCE", "TIMEOUT", "CANCELLED", "REENTRANT"
    };
    static const char *const results[] = {
        "NONE", "EXITED", "FAILED", "CRASHED", "TIMEOUT", "CANCELLED", "RELEASE_FAILED"
    };
    if (!state->play_requested) {
        return;
    }
    char *env[] = {"LANG=C", NULL};
    static pf_play_plan play;
    pf_runtime runtime = {0};
    pf_process process;
    pf_runtime_status status = PF_RUNTIME_ERR_ARGUMENT;
    pf_emulator_span relative = span(state->play_id + state->play_path_offset);
    if (pf_play_build(state->emulators, state->play_system, span(emulator_root), span(rom_root),
                      relative, env, &play) == PF_EMULATOR_OK &&
        inputs_available(&state->emulators->entries[state->play_system], emulator_root,
                         rom_root, relative)) {
        const uint64_t timeout_ms = 6u * 60u * 60u * 1000u;
        pf_process_runtime_init(&runtime, &process, &play.request, milliseconds, NULL, timeout_ms);
        status = pf_runtime_launch(&runtime, PF_RUNTIME_RES_ALL);
        while (runtime.state != PF_RUNTIME_IDLE) {
            status = pf_runtime_step(&runtime);
            if (runtime.state == PF_RUNTIME_RUNNING) {
                const struct timespec delay = {0, 10000000};
                nanosleep(&delay, NULL);
            }
        }
    }
    pf_launcher_play_finished(state, status, runtime.last_result);
    if (trace) {
        fprintf(trace, "action=play status=%s result=%s\n", statuses[status],
                results[runtime.last_result]);
        fflush(trace);
    }
}
