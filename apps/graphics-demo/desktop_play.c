#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "desktop_play.h"
#include "pf_play.h"
#include "pf_process.h"
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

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

static FILE *open_regular_map(const char *file)
{
    int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(file, flags);
    if (fd < 0) {
        return NULL;
    }
    struct stat info;
    FILE *input = NULL;
    if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && fcntl(fd, F_SETFL, 0) == 0) {
        input = fdopen(fd, "rb");
    }
    if (!input) {
        close(fd);
    }
    return input;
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
    FILE *input = open_regular_map(file);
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

uint64_t pf_desktop_clock(void *context)
{
    (void)context;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return UINT64_MAX;
    }
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

struct play_clock {
    const pf_desktop_play_loop *loop;
    uint64_t sample;
};

static uint64_t play_now(void *context)
{
    struct play_clock *clock = context;
    if (clock->sample != UINT64_MAX) {
        clock->sample = clock->loop->clock(clock->loop->context);
    }
    return clock->sample;
}

void pf_desktop_delay(void)
{
    const struct timespec delay = {0, 10000000};
    nanosleep(&delay, NULL);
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
                     FILE *trace, const pf_desktop_play_loop *loop)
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
        struct play_clock clock = {loop, 0};
        pf_process_runtime_init(&runtime, &process, &play.request, play_now, &clock, timeout_ms);
        status = pf_runtime_launch(&runtime, PF_RUNTIME_RES_ALL);
        if (status == PF_RUNTIME_OK) {
            status = pf_runtime_step(&runtime);
        }
        while (runtime.state == PF_RUNTIME_RUNNING) {
            if (loop->quit_requested && loop->quit_requested(loop->context)) {
                status = pf_runtime_cancel(&runtime);
                break;
            }
            status = pf_runtime_step(&runtime);
            if (runtime.state == PF_RUNTIME_RUNNING) {
                loop->delay();
            }
        }
        /* Input may also arrive during the final poll or synchronous cleanup. */
        if (loop->quit_requested) {
            loop->quit_requested(loop->context);
        }
    }
    pf_launcher_play_finished(state, status, runtime.last_result);
    if (trace) {
        fprintf(trace, "action=play status=%s result=%s\n", statuses[status],
                results[runtime.last_result]);
        fflush(trace);
    }
}
