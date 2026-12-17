#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "desktop_play.h"
#include "pf_game_posix.h"
#include "pf_play.h"
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const pf_emu_meta *loaded_meta;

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
    loaded_meta = NULL;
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

const pf_emulator_map *pf_desktop_load_metadata(pf_desktop_emulators *storage,
                                                const pf_emulator_map *map,
                                                const char *file, FILE *err)
{
    static const char *const names[] = {"OK", "CORRUPT", "UNSUPPORTED", "NO_ADAPTER",
        "INVALID", "LIMIT", "UNKNOWN_SYSTEM", "DUPLICATE", "IO"};
    loaded_meta = NULL;
    if (!file) return map;
    const char *failure = "IO";
    FILE *input = open_regular_map(file);
    if (input) {
        size_t size = fread(storage->meta_bytes, 1, PF_EMU_META_MAX_FILE + 1u, input);
        int failed = ferror(input);
        if (!fclose(input) && !failed) {
            pf_emulator_status status = size > PF_EMU_META_MAX_FILE ? PF_EMULATOR_LIMIT
                : pf_emu_meta_parse(&storage->meta, storage->meta_bytes, size);
            if (status == PF_EMULATOR_OK) {
                static pf_emu_registry scratch;
                if (pf_emu_registry_init(&scratch, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) ==
                    PF_EMU_OK) {
                    pf_emu_status cross = pf_emu_registry_add_meta(&scratch, map, &storage->meta);
                    if (cross == PF_EMU_OK) {
                        loaded_meta = &storage->meta;
                        return map;
                    }
                    failure = pf_emu_status_name(cross);
                }
            } else failure = names[status];
        }
    }
    fprintf(err, "Emulator metadata %s (%s)\n", failure, file);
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

/* Q30: Play runs through the Gaming Runtime session (registry discovery, launch validation,
 * optional per-game save directory, Q10 coordinator, Q21 process adapter). Large state is
 * static: one launch at a time, and 32-bit frames stay below the 4 KiB gate. */
static pf_emu_registry play_registry;
static pf_game_session play_session;
static pf_game_posix play_posix;

static void trace_saves(FILE *trace, const pf_game_report *report)
{
    static const char *const presence[] = {"ABSENT", "EMPTY", "PRESENT"};
    const char *after = report->save_after_status < 0 ? "NONE"
        : report->save_after_status == PF_SAVE_OK ? presence[report->save_after]
        : pf_save_status_name((pf_save_status)report->save_after_status);
    fprintf(trace, "action=play-saves game=%s emulator=%s before=%s after=%s files=%u shrunk=%d\n",
            pf_game_status_name(report->status), report->emulator_id[0] ? report->emulator_id : "-",
            report->status == PF_GAME_SAVE ? pf_save_status_name(report->save)
                                           : presence[report->save_before],
            after, (unsigned)report->inventory_after.files, report->save_shrunk);
}

/* Imports the loaded PFEM map with HOST ABI and every resource, then probes it under
 * emulator_root. Returns 0 when the registry cannot be built or discovered. */
static int discover(const pf_emulator_map *map, const char *emulator_root)
{
    pf_emu_probe probe = {pf_game_posix_probe, NULL};
    return map && emulator_root &&
           pf_emu_registry_init(&play_registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK &&
           (loaded_meta
                ? pf_emu_registry_add_meta(&play_registry, map, loaded_meta) == PF_EMU_OK
                : pf_emu_registry_add_pfem(&play_registry, map, PF_EMU_ABI_HOST,
                                           PF_RUNTIME_RES_ALL) == PF_EMU_OK) &&
           pf_emu_registry_discover(&play_registry, span(emulator_root), &probe) == PF_EMU_OK;
}

void pf_desktop_refresh_emulators(pf_launcher *state, const char *emulator_root)
{
    if (!state) {
        return;
    }
    state->emulator_registry = NULL;
    /* While a launch is pending the session borrows the registry; leave it alone. */
    if (state->play_requested || pf_launcher_screen(state) != PF_SCREEN_DETAILS) {
        return;
    }
    if (discover(state->emulators, emulator_root)) {
        state->emulator_registry = &play_registry;
    }
}

void pf_desktop_play(pf_launcher *state, const char *emulator_root, const char *rom_root,
                     const char *save_root, FILE *trace, const pf_desktop_play_loop *loop)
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
    struct play_clock clock = {loop, 0};
    pf_game_host host;
    pf_game_posix_host(&play_posix, &host);
    pf_game_session_init(&play_session, &play_registry, &host, play_now, &clock);
    pf_runtime_status status = PF_RUNTIME_ERR_ARGUMENT;
    pf_runtime_result result = PF_RUNTIME_RESULT_NONE;
    pf_game_request request = {0};
    request.game_id = state->play_id;
    request.rom_root_id = state->rom_root_id;
    request.system = state->play_system;
    request.rom_root = span(rom_root);
    request.relative = span(state->play_id + state->play_path_offset);
    request.save_mode = save_root ? PF_GAME_SAVE_REQUIRED : PF_GAME_SAVE_NONE;
    request.save_root = span(save_root);
    request.timeout_ms = PF_GAME_DEFAULT_TIMEOUT_MS;
    pf_game_status game = PF_GAME_INVALID_REQUEST;
    if (discover(state->emulators, emulator_root)) {
        game = pf_game_prepare(&play_session, &request);
    }
    if (game == PF_GAME_OK) {
        game = pf_game_start(&play_session);
        while (game == PF_GAME_OK) {
            if (loop->quit_requested && loop->quit_requested(loop->context)) {
                game = pf_game_cancel(&play_session);
                break;
            }
            game = pf_game_step(&play_session);
            if (game == PF_GAME_OK) {
                loop->delay();
            }
        }
        /* Input may also arrive during the final poll or synchronous cleanup. */
        if (loop->quit_requested) {
            loop->quit_requested(loop->context);
        }
        status = play_session.report.runtime_status;
        result = play_session.report.runtime_result;
    }
    /* Failures before launch keep the Q24 shape: ARGUMENT with no runtime result. */
    pf_launcher_play_finished(state, status, result);
    if (trace) {
        fprintf(trace, "action=play status=%s result=%s\n", statuses[status], results[result]);
        if (save_root) {
            play_session.report.status = game;
            trace_saves(trace, &play_session.report);
        }
        fflush(trace);
    }
}
