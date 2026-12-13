#ifndef PF_GAMING_REGISTRY_H
#define PF_GAMING_REGISTRY_H

/* Q30a emulator registry: discovery, compatibility and deterministic selection.
 * Contract: docs/contracts/GAMING_RUNTIME.md. Portable C11. The registry performs no file
 * calls; availability is observed through the caller's probe. Launch vectors stay in PFEM. */
#include "pf_emulator.h"
#include "pf_runtime.h"
#include <stddef.h>
#include <stdint.h>

#define PF_EMU_MAX_EMULATORS 32u
#define PF_EMU_MAX_ID 32u        /* bytes; grammar [a-z0-9][a-z0-9._-]* */
#define PF_EMU_MAX_EXTENSIONS 8u
#define PF_EMU_MAX_EXTENSION 15u /* bytes; grammar [a-z0-9]+, compared ASCII case-blind */
#define PF_EMU_MAX_PRIORITY 255u /* lower is preferred */
#define PF_EMU_DEFAULT_PRIORITY 128u

/* Values are stable. Argument errors are reported before any registry change. */
typedef enum {
    PF_EMU_OK = 0,
    PF_EMU_INVALID = 1,            /* invalid argument or descriptor field */
    PF_EMU_DUPLICATE = 2,          /* emulator ID already registered */
    PF_EMU_FULL = 3,               /* PF_EMU_MAX_EMULATORS records exist */
    PF_EMU_NO_ADAPTER = 4,         /* the PFEM map has no row for the system */
    PF_EMU_NOT_FOUND = 5,          /* explicitly requested ID is not registered */
    PF_EMU_WRONG_SYSTEM = 6,       /* explicitly requested ID serves another system */
    PF_EMU_UNAVAILABLE = 7,        /* explicitly requested emulator is not AVAILABLE */
    PF_EMU_UNSUPPORTED_FORMAT = 8, /* no candidate for the system accepts the ROM format */
    PF_EMU_NONE_AVAILABLE = 9,     /* format-compatible candidates exist, none AVAILABLE */
    PF_EMU_NO_EMULATOR = 10,       /* no record serves the system */
    PF_EMU_REENTRANT = 11,         /* called from a probe callback during discovery */
    PF_EMU_MISSING_METADATA = 12,  /* PFEM row has no PFER metadata */
    PF_EMU_STATUS_COUNT = 13
} pf_emu_status;

/* Declared binary interface of the executable and its optional core. The registry compares
 * tags; it reads no ELF header. UNKNOWN is a legal declaration that is never launchable. */
typedef enum {
    PF_EMU_ABI_UNKNOWN = 0,
    PF_EMU_ABI_HOST = 1,          /* native program built for the running host */
    PF_EMU_ABI_MIPSEL_O32_HF = 2, /* MIPS32 little-endian, o32, hard float (HC1600 stock) */
    PF_EMU_ABI_COUNT = 3
} pf_emu_abi;

typedef enum {
    PF_EMU_SOURCE_CONFIGURED = 0, /* operator-supplied map under a PocketForge emulator root */
    PF_EMU_SOURCE_STOCK = 1,      /* stock firmware executable or core */
    PF_EMU_SOURCE_COUNT = 2
} pf_emu_source;

/* Discovery result per record. Precedence is the order below (static checks first). */
typedef enum {
    PF_EMU_STATE_AVAILABLE = 0,
    PF_EMU_STATE_UNPROBED = 1,
    PF_EMU_STATE_ABI_UNKNOWN = 2,
    PF_EMU_STATE_ABI_MISMATCH = 3,
    PF_EMU_STATE_UNVERIFIED_STOCK = 4,
    PF_EMU_STATE_RESOURCES_UNAVAILABLE = 5,
    PF_EMU_STATE_MISSING_EXECUTABLE = 6,
    PF_EMU_STATE_EXECUTABLE_NOT_REGULAR = 7,
    PF_EMU_STATE_EXECUTABLE_NOT_PERMITTED = 8,
    PF_EMU_STATE_MISSING_CORE = 9,
    PF_EMU_STATE_CORE_NOT_REGULAR = 10,
    PF_EMU_STATE_PROBE_ERROR = 11,
    PF_EMU_STATE_COUNT = 12
} pf_emu_state;

typedef enum {
    PF_EMU_ROLE_EXECUTABLE = 0,
    PF_EMU_ROLE_CORE = 1,
    PF_EMU_ROLE_ROM = 2
} pf_emu_role;

typedef enum {
    PF_EMU_PROBE_REGULAR = 0,
    PF_EMU_PROBE_MISSING = 1,
    PF_EMU_PROBE_NOT_REGULAR = 2,
    PF_EMU_PROBE_NOT_EXECUTABLE = 3, /* meaningful for PF_EMU_ROLE_EXECUTABLE only */
    PF_EMU_PROBE_ERROR = 4
} pf_emu_probe_result;

/* root is an absolute NUL-terminated directory; relative already passed Q07 lexical rules.
 * Any return outside the role's domain is treated as PF_EMU_PROBE_ERROR. */
typedef struct {
    pf_emu_probe_result (*file)(void *context, pf_emu_role role, const char *root,
                                pf_emulator_span relative);
    void *context;
} pf_emu_probe;

/* Borrowed input. map must be a parsed PFEM map; it and its bytes must outlive the registry.
 * extensions may be NULL only with extension_count zero; zero declares no format filter. */
typedef struct {
    const char *id;
    const pf_emulator_map *map;
    uint32_t system;
    pf_emu_abi abi;
    pf_emu_source source;
    int stock_load_verified; /* nonzero only after an independent-process load test */
    unsigned resources;      /* nonzero subset of PF_RUNTIME_RES_ALL */
    unsigned priority;       /* 0..PF_EMU_MAX_PRIORITY */
    const char *const *extensions;
    size_t extension_count;
} pf_emu_descriptor;

/* Read-only for callers. entry is borrowed from the descriptor's map. */
typedef struct {
    char id[PF_EMU_MAX_ID + 1u];
    const pf_emulator_entry *entry;
    uint32_t system;
    pf_emu_abi abi;
    pf_emu_source source;
    int stock_load_verified;
    unsigned resources;
    unsigned priority;
    char extensions[PF_EMU_MAX_EXTENSIONS][PF_EMU_MAX_EXTENSION + 1u];
    size_t extension_count;
    pf_emu_state state;
} pf_emu_record;

/* Caller-owned, about 8 KiB: allocate statically or on the heap on the device. */
typedef struct {
    pf_emu_record records[PF_EMU_MAX_EMULATORS];
    size_t count;
    pf_emu_abi host_abi;
    unsigned available_resources;
    char emulator_root[PF_EMULATOR_MAX_ROOT + 1u]; /* set by discovery, "" before */
    int discovering;
} pf_emu_registry;

typedef struct {
    pf_emu_status status;
    const pf_emu_record *record;  /* selected record, NULL unless OK */
    const pf_emu_record *blocker; /* UNAVAILABLE/NONE_AVAILABLE: preferred blocked record */
    size_t candidates;            /* records serving the system */
    size_t format_matches;        /* of those, records accepting the ROM format */
} pf_emu_selection;

/* host_abi must be a known ABI and resources a subset of PF_RUNTIME_RES_ALL. INVALID with a
 * non-NULL registry leaves it empty and unusable for discovery. */
pf_emu_status pf_emu_registry_init(pf_emu_registry *registry, pf_emu_abi host_abi,
                                   unsigned available_resources);
/* Validates the whole descriptor first; any error leaves the registry unchanged. The new
 * record is UNPROBED until the next discovery. */
pf_emu_status pf_emu_registry_add(pf_emu_registry *registry, const pf_emu_descriptor *d);
/* One CONFIGURED record per PFEM row in PFC1 ID order: ID = system key, default priority, no
 * format filter. All-or-nothing: an error leaves the registry unchanged. */
pf_emu_status pf_emu_registry_add_pfem(pf_emu_registry *registry, const pf_emulator_map *map,
                                       pf_emu_abi abi, unsigned resources);
/* One record per PFEM row in PFC1 ID order using strict PFER metadata. Both directions must
 * match exactly; an error leaves the registry unchanged. */
struct pf_emu_meta;
pf_emu_status pf_emu_registry_add_meta(pf_emu_registry *registry, const pf_emulator_map *map,
                                       const struct pf_emu_meta *meta);
/* Recomputes every record's state under emulator_root (absolute, PFEM root rules). Static
 * checks never call the probe. Argument errors change nothing. */
pf_emu_status pf_emu_registry_discover(pf_emu_registry *registry,
                                       pf_emulator_span emulator_root,
                                       const pf_emu_probe *probe);
/* emulator_id NULL selects automatically: AVAILABLE, format-compatible, lowest priority,
 * then bytewise-smallest ID. An explicit ID never falls back to another emulator. */
pf_emu_status pf_emu_select(const pf_emu_registry *registry, uint32_t system,
                            pf_emulator_span relative, const char *emulator_id,
                            pf_emu_selection *selection);
/* 1 when the record has no format filter or the ROM extension is declared. */
int pf_emu_accepts(const pf_emu_record *record, pf_emulator_span relative);
/* Stable uppercase names; "INVALID" for out-of-range values. */
const char *pf_emu_status_name(pf_emu_status status);
const char *pf_emu_state_name(pf_emu_state state);

#endif
