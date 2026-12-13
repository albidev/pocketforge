#ifndef PF_GAME_SESSION_H
#define PF_GAME_SESSION_H

/* Q30c game launch contract and lifecycle. Contract: docs/contracts/GAMING_RUNTIME.md.
 * Portable C11 orchestration over pf_emu_registry, PFEM expansion, pf_save_path and the Q10
 * pf_runtime coordinator. Every file, directory and process operation goes through the
 * caller's pf_game_host; nothing here builds a shell command. */
#include "pf_gaming_registry.h"
#include "pf_gaming_state.h"
#include "pf_process_request.h"
#include "pf_runtime.h"
#include "pf_save.h"
#include <stddef.h>
#include <stdint.h>

#define PF_GAME_ENV_STRING_MAX 1023u /* equals PF_PROCESS_STRING_MAX (Q21) */
#define PF_GAME_SAVE_ENV "PF_SAVE_DIR="
#define PF_GAME_DEFAULT_TIMEOUT_MS (6u * 60u * 60u * 1000u)

/* Values are stable. The first failing check wins, in this order. */
typedef enum {
    PF_GAME_OK = 0,
    PF_GAME_INVALID_REQUEST = 1, /* argument, span, root or timeout violation */
    PF_GAME_ID_MISMATCH = 2,     /* game_id is not the Q07 ID of root ID, system and path */
    PF_GAME_NO_EMULATOR = 3,     /* selection failed; see report.selection */
    PF_GAME_PLAN = 4,            /* PFEM expansion failed; see report.plan */
    PF_GAME_ROM_MISSING = 5,     /* ROM is not a regular file; see report.rom */
    PF_GAME_SAVE = 6,            /* save path, assessment or preparation; see report.save */
    PF_GAME_BUSY = 7,            /* session is not IDLE or FINISHED */
    PF_GAME_REENTRANT = 8,       /* called from a host callback */
    PF_GAME_LAUNCH = 9,          /* coordinator rejected launch or start failed */
    PF_GAME_EXITED = 10,         /* emulator exited with status zero */
    PF_GAME_FAILED = 11,         /* nonzero exit, adapter failure */
    PF_GAME_CRASHED = 12,        /* killed by a signal */
    PF_GAME_TIMEOUT = 13,
    PF_GAME_CANCELLED = 14,
    PF_GAME_RELEASE_FAILED = 15, /* game ended but a lease or cleanup failed */
    PF_GAME_STATUS_COUNT = 16
} pf_game_status;

typedef enum {
    PF_GAME_IDLE = 0,
    PF_GAME_READY = 1,    /* validated, saves assessed and prepared, not started */
    PF_GAME_RUNNING = 2,  /* coordinator between launch and launcher restoration */
    PF_GAME_FINISHED = 3  /* report complete; launcher restored */
} pf_game_state;

typedef enum {
    PF_GAME_SAVE_REQUIRED = 0, /* save_root must exist; directories are created */
    PF_GAME_SAVE_NONE = 1      /* no save directory; PF_SAVE_DIR is not exported */
} pf_game_save_mode;

typedef struct {
    const char *game_id;          /* Q07 "game:v1:" ID, NUL-terminated */
    const char *rom_root_id;      /* NULL means "main" */
    uint32_t system;              /* PFC1 system ID */
    pf_emulator_span rom_root;    /* absolute */
    pf_emulator_span relative;    /* ROM path below rom_root */
    const char *emulator_id;      /* NULL selects automatically */
    pf_game_save_mode save_mode;
    pf_emulator_span save_root;   /* absolute; ignored with PF_GAME_SAVE_NONE */
    uint64_t timeout_ms;          /* 0 means PF_GAME_DEFAULT_TIMEOUT_MS */
} pf_game_request;

/* Host operations. Each must be synchronous and must not call back into the session.
 * bind_runtime initializes runtime with an adapter that launches request (for example
 * pf_process_runtime_init); the request storage stays valid until FINISHED. */
typedef struct {
    pf_emu_probe_result (*rom)(void *context, const char *rom_root, pf_emulator_span relative);
    pf_save_status (*save_assess)(void *context, const char *save_root, const char *relative,
                                  pf_save_presence *presence, pf_save_inventory *inventory);
    pf_save_status (*save_prepare)(void *context, const char *save_root, const char *relative,
                                   unsigned *created);
    void (*bind_runtime)(void *context, pf_runtime *runtime, const pf_process_request *request,
                         pf_runtime_clock clock, void *clock_context, uint64_t timeout_ms);
    void *context;
} pf_game_host;

typedef struct {
    pf_game_status status;
    pf_emu_status selection;
    pf_emu_state emulator_state;  /* selected record, or the blocker on UNAVAILABLE */
    pf_emulator_status plan;
    pf_emu_probe_result rom;
    pf_save_status save;
    pf_runtime_status runtime_status;
    pf_runtime_result runtime_result;
    pf_save_presence save_before;
    pf_save_inventory inventory_before;
    pf_save_presence save_after;
    pf_save_inventory inventory_after;
    unsigned save_directories_created;
    int save_after_status; /* pf_save_status of the post-run assessment, -1 if not run */
    int save_shrunk;       /* fewer files or bytes after the run, or post-run assessment
                              failed: a possible save regression to surface, never repair */
    char emulator_id[PF_EMU_MAX_ID + 1u];
} pf_game_report;

/* Caller-owned with a stable address, about 22 KiB. Fields are read-only for callers. */
typedef struct {
    pf_game_state state;
    pf_game_report report;
    const pf_emu_registry *registry;
    pf_game_host host;
    pf_runtime_clock clock;
    void *clock_context;
    pf_runtime runtime;
    pf_emulator_plan plan;
    pf_process_request request;
    char *envp[3];
    char lang_env[sizeof "LANG=C"];
    char save_env[PF_GAME_ENV_STRING_MAX + 1u];
    char save_root[PF_SAVE_MAX_ROOT + 1u];
    char save_path[PF_SAVE_PATH_CAPACITY];
    size_t save_relative;
    char rom_root[PF_EMULATOR_MAX_ROOT + 1u];
    char game_id[PF_GS_MAX_GAME_ID + 1u];
    uint64_t timeout_ms;
    unsigned resources; /* selected record's declaration */
    int save_enabled;
    int in_host;
} pf_game_session;

/* registry must have been discovered; it and host are borrowed until the session is
 * reinitialized. Missing host callbacks make every prepare INVALID_REQUEST. */
void pf_game_session_init(pf_game_session *session, const pf_emu_registry *registry,
                          const pf_game_host *host, pf_runtime_clock clock,
                          void *clock_context);
/* IDLE or FINISHED -> READY on success, else FINISHED with a structured report. Does not
 * touch the coordinator. Creates only missing save directories. */
pf_game_status pf_game_prepare(pf_game_session *session, const pf_game_request *request);
/* READY -> RUNNING (and first step), or FINISHED on launch failure. */
pf_game_status pf_game_start(pf_game_session *session);
/* RUNNING: one coordinator step. Returns PF_GAME_OK while running, else the final status. */
pf_game_status pf_game_step(pf_game_session *session);
/* READY -> FINISHED (CANCELLED, nothing launched); RUNNING -> synchronous coordinator cancel. */
pf_game_status pf_game_cancel(pf_game_session *session);

const char *pf_game_status_name(pf_game_status status);
const char *pf_game_state_name(pf_game_state state);

#endif
