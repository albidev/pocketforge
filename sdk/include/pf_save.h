#ifndef PF_SAVE_H
#define PF_SAVE_H

/* Q30b per-game save directories. Contract: docs/contracts/GAMING_RUNTIME.md.
 * pf_save_path is portable C11 (sdk/src/save_path.c). pf_save_prepare and pf_save_assess
 * are the host POSIX backend (sdk/src/save_posix.c). Nothing here deletes, renames or
 * writes a file; the only write is creating missing directories below an existing root. */
#include <stddef.h>
#include <stdint.h>

#define PF_SAVE_MAX_ROOT 1023u      /* absolute save root, bytes */
#define PF_SAVE_MAX_COMPONENT 255u  /* one encoded directory name, bytes */
#define PF_SAVE_PATH_CAPACITY 4096u /* absolute save directory including NUL */
#define PF_SAVE_LEAF_SUFFIX "%save"
#define PF_SAVE_MAX_ENTRIES 4096u   /* assessment stops counting after this many entries */
#define PF_SAVE_MAX_DEPTH 8u        /* assessment descends at most this many levels */

typedef enum {
    PF_SAVE_OK = 0,
    PF_SAVE_INVALID = 1,      /* invalid argument, root, ROM root ID, system or path */
    PF_SAVE_LIMIT = 2,        /* encoded component or whole path exceeds its bound */
    PF_SAVE_ROOT_MISSING = 3, /* save root absent or not a directory; never created */
    PF_SAVE_UNSAFE = 4,       /* existing component is a symlink or not a directory */
    PF_SAVE_READ_ONLY = 5,    /* EROFS, EACCES or EPERM */
    PF_SAVE_IO = 6,           /* any other failure */
    PF_SAVE_STATUS_COUNT = 7
} pf_save_status;

typedef enum {
    PF_SAVE_ABSENT = 0,  /* the game's save directory does not exist yet */
    PF_SAVE_EMPTY = 1,   /* exists and holds no entries */
    PF_SAVE_PRESENT = 2  /* holds at least one entry */
} pf_save_presence;

typedef struct {
    uint32_t files;       /* regular files, any depth */
    uint32_t directories; /* subdirectories, any depth */
    uint32_t other;       /* symlinks, FIFOs, devices, sockets: counted, never followed */
    uint64_t bytes;       /* regular file sizes, saturating at UINT64_MAX */
    int truncated;        /* entry or depth bound reached; counts are a lower bound */
} pf_save_inventory;

/* <save_root>/<enc root ID>/<system key>/<enc c1>/.../<enc leaf>%save, joined with single
 * slashes. Encoding keeps [a-z0-9_-] and interior dots; every other byte becomes %XX (upper
 * hex). out receives the absolute path; *relative_offset (optional) is the index of the
 * part below save_root. Lengths exclude NUL. Error writes "" when out is usable. */
pf_save_status pf_save_path(const char *save_root, size_t save_root_length,
                            const char *rom_root_id, uint32_t system, const char *relative,
                            size_t relative_length, char *out, size_t capacity,
                            size_t *relative_offset);

/* Creates the missing directories of relative (a pf_save_path suffix) below save_root, one
 * component at a time, mode 0700, never following a symlink. created (optional) counts new
 * directories, including on error. Existing directories and files are left untouched. */
pf_save_status pf_save_prepare(const char *save_root, const char *relative, unsigned *created);

/* Read-only inventory of the game's save directory. A missing directory is OK + ABSENT.
 * Outputs are zeroed first and stay zero on error. */
pf_save_status pf_save_assess(const char *save_root, const char *relative,
                              pf_save_presence *presence, pf_save_inventory *inventory);

const char *pf_save_status_name(pf_save_status status);

#endif
