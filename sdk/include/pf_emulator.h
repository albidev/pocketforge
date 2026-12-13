#ifndef PF_EMULATOR_H
#define PF_EMULATOR_H

#include "pf_catalog.h"
#include <stddef.h>

#define PF_EMULATOR_MAX_FILE 4096u
#define PF_EMULATOR_MAX_ARGC 16u
#define PF_EMULATOR_MAX_TOKEN 255u
#define PF_EMULATOR_MAX_ROOT 1023u
#define PF_EMULATOR_ARGV_BYTES 4096u

typedef enum {
    PF_EMULATOR_OK = 0,
    PF_EMULATOR_CORRUPT = 1,
    PF_EMULATOR_UNSUPPORTED = 2,
    PF_EMULATOR_NO_ADAPTER = 3,
    PF_EMULATOR_INVALID = 4,
    PF_EMULATOR_LIMIT = 5,
    PF_EMULATOR_UNKNOWN_SYSTEM = 6,
    PF_EMULATOR_DUPLICATE = 7
} pf_emulator_status;

typedef struct {
    const char *data;
    size_t length;
} pf_emulator_span;

typedef struct {
    pf_emulator_span executable;
    pf_emulator_span core;
    pf_emulator_span args[PF_EMULATOR_MAX_ARGC - 1];
    size_t count;
} pf_emulator_entry;

typedef struct {
    pf_emulator_entry entries[PF_CATALOG_SYSTEM_COUNT];
} pf_emulator_map;

typedef struct {
    char *argv[PF_EMULATOR_MAX_ARGC + 1];
    size_t argc;
    char cwd[PF_EMULATOR_MAX_ROOT + 1];
    char storage[PF_EMULATOR_ARGV_BYTES];
} pf_emulator_plan;

/* Borrows immutable input for the map lifetime. Error clears the map. */
pf_emulator_status pf_emulator_parse(pf_emulator_map *map, const char *data, size_t length);

/* Returns an immutable borrowed entry on success, NULL on failure. */
pf_emulator_status pf_emulator_lookup(const pf_emulator_map *map, uint32_t system,
                                      const pf_emulator_entry **entry);

/* All inputs are disjoint from plan. argv[0] is the absolute executable.
 * argv points into plan's storage: keep plan at its original address. Error clears plan. */
pf_emulator_status pf_emulator_build(const pf_emulator_map *map, uint32_t system,
                                     pf_emulator_span emulator_root, pf_emulator_span rom_root,
                                     pf_emulator_span relative, pf_emulator_plan *plan);

/* Same expansion for an entry returned by pf_emulator_lookup on a parsed map. The row is not
 * re-validated. NULL entry is INVALID, an empty entry NO_ADAPTER. Error clears plan. */
pf_emulator_status pf_emulator_build_entry(const pf_emulator_entry *entry,
                                           pf_emulator_span emulator_root,
                                           pf_emulator_span rom_root, pf_emulator_span relative,
                                           pf_emulator_plan *plan);

#endif
