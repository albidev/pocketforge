#ifndef PF_EMULATOR_META_H
#define PF_EMULATOR_META_H

/* PFER v1 metadata sidecar; see docs/contracts/EMULATOR_META.md. */
#include "pf_emulator.h"
#include "pf_gaming_registry.h"

#define PF_EMU_META_MAX_ROWS PF_CATALOG_SYSTEM_COUNT
#define PF_EMU_META_MAX_FILE 4096u

typedef struct {
    uint32_t system;
    char id[PF_EMU_MAX_ID + 1u];
    pf_emu_abi abi;
    pf_emu_source source;
    int stock_load_verified;
    unsigned resources;
    unsigned priority;
    char extensions[PF_EMU_MAX_EXTENSIONS][PF_EMU_MAX_EXTENSION + 1u];
    size_t extension_count;
} pf_emu_meta_row;

/* Caller-owned (currently about 6.8 KiB including parser scratch); allocate statically or heap. */
typedef struct pf_emu_meta {
    pf_emu_meta_row rows[PF_EMU_META_MAX_ROWS];
    size_t count;
    char parse_bytes[PF_EMU_META_MAX_FILE + 1u];
} pf_emu_meta;

/* Copies all strings. bytes is borrowed only for this call and must not overlap meta.
 * Errors clear meta. */
pf_emulator_status pf_emu_meta_parse(pf_emu_meta *meta, const char *bytes, size_t size);

#endif
