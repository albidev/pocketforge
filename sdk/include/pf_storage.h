#ifndef PF_STORAGE_H
#define PF_STORAGE_H
#include <stddef.h>
#include <stdint.h>
#include "pf_catalog.h"

/* Contract: docs/contracts/STORAGE.md. Statuses map one-to-one to the Python
 * mirror (pocketforge.storage.StorageError.status). */
#define PF_STORAGE_SYSTEM_COUNT PF_CATALOG_SYSTEM_COUNT /* frozen PFC1 system IDs */
#define PF_STORAGE_MAX_RELATIVE 1023u /* encoded bytes of a relative path */
#define PF_STORAGE_MAX_ROOT_ID 32u    /* bytes of a ROM root ID */
#define PF_STORAGE_MAX_PATH 4096u

typedef enum {
    PF_STORAGE_OK=0,
    PF_STORAGE_INVALID=1,     /* unsafe/invalid argument, symlink or wrong entry type */
    PF_STORAGE_IO=2,          /* missing root/parent, ENOSPC, EIO, other errno */
    PF_STORAGE_READ_ONLY=3,   /* no write bits on the directory, EROFS, EACCES, EPERM */
    PF_STORAGE_INTERRUPTED=4  /* test fault point reached; temp file left behind */
} pf_storage_status;

typedef enum {
    PF_STORAGE_FAULT_NONE=0,
    PF_STORAGE_FAULT_AFTER_TEMP_WRITE=1, /* data written, not synced, not renamed */
    PF_STORAGE_FAULT_BEFORE_RENAME=2     /* data written and synced, not renamed */
} pf_storage_fault;

/* game:v1:<rom-root-id>:<system-id>:<relative-ROM-path>. The ROM root ID matches
 * [a-z0-9][a-z0-9._-]{0,31}; the path is validated, never normalized. The ID
 * changes on rename, move, or root rename (see STORAGE.md section 3). */
pf_storage_status pf_storage_game_id(const char *rom_root_id,uint32_t system_id,
                                      const char *relative_path,size_t relative_length,
                                      char *out,size_t capacity);
/* Validates a relative path and joins it beneath an existing, canonicalized root
 * directory. Existing components must not be symlinks; intermediate components
 * must be directories; an existing final component must be a regular file or a
 * directory. Missing components are allowed. */
pf_storage_status pf_storage_join(const char *root,const char *relative_path,
                                  size_t relative_length,char *out,size_t capacity);
/* Atomically replaces root/relative_path (an existing target must be a regular
 * file) through pf_storage_join: hidden short temp file in the same directory,
 * write, fsync, rename, fsync directory. The new file has mode 0600. An error
 * reported after the rename means the new content may already be visible. */
pf_storage_status pf_storage_atomic_write(const char *root,const char *relative_path,
                                          size_t relative_length,const void *data,
                                          size_t length,pf_storage_fault fault);
#endif
