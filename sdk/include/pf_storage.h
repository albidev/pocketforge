#ifndef PF_STORAGE_H
#define PF_STORAGE_H
#include <stddef.h>
#include <stdint.h>

#define PF_STORAGE_SYSTEM_COUNT 14u
#define PF_STORAGE_MAX_RELATIVE 1023u
#define PF_STORAGE_MAX_PATH 4096u

typedef enum {
    PF_STORAGE_OK=0,
    PF_STORAGE_INVALID=1,
    PF_STORAGE_IO=2,
    PF_STORAGE_READ_ONLY=3,
    PF_STORAGE_INTERRUPTED=4
} pf_storage_status;

typedef enum {
    PF_STORAGE_FAULT_NONE=0,
    PF_STORAGE_FAULT_AFTER_TEMP_WRITE=1,
    PF_STORAGE_FAULT_BEFORE_RENAME=2
} pf_storage_fault;

/* IDs reuse the frozen PFC1 system IDs. The canonical relative ROM path is
 * included verbatim; this is collision-free but changes on rename or move. */
pf_storage_status pf_storage_game_id(uint32_t system_id,const char *relative_path,
                                      size_t relative_length,char *out,size_t capacity);
/* Validate a normalized UTF-8 relative path and join beneath an existing root.
 * Existing symlinks in path components are rejected. Root is canonicalized. */
pf_storage_status pf_storage_join(const char *root,const char *relative_path,
                                  size_t relative_length,char *out,size_t capacity);
/* Atomically replace one file under a caller-authorized writable root. Fault
 * points are deterministic interruption simulation; they leave the hidden
 * temp file as a real crash would. */
pf_storage_status pf_storage_atomic_write(const char *target,const void *data,size_t length,
                                          pf_storage_fault fault);
#endif
