#ifndef PF_METADATA_H
#define PF_METADATA_H

#include <stddef.h>
#include <stdint.h>

#define PF_METADATA_MAX_GAMES 65535u
#define PF_METADATA_NO_PARENT UINT16_MAX
#define PF_METADATA_LANGUAGE_BYTES 23u

enum {
    PF_METADATA_UNKNOWN_REGION = 1,
    PF_METADATA_UNKNOWN_LANGUAGE = 2,
    PF_METADATA_CLONE = 4,
    PF_METADATA_DANGLING = 8,
    PF_METADATA_CONFLICT = 16
};

typedef enum {
    PF_METADATA_OK = 0,
    PF_METADATA_INVALID = 1,
    PF_METADATA_VERSION = 2,
    PF_METADATA_CATALOG_MISMATCH = 3
} pf_metadata_status;

typedef struct {
    const uint8_t *data;
    uint32_t count;
} pf_metadata;

typedef struct {
    uint8_t flags;
    uint8_t regions;
    uint8_t languages[PF_METADATA_LANGUAGE_BYTES];
    uint16_t parent;
} pf_metadata_entry;

/* Supply a validated PFC1 snapshot and disjoint outputs. Only the immutable PFM1 buffer
 * is borrowed after open. Failure clears the view. See docs/contracts/PFM1.md. */
pf_metadata_status pf_metadata_open(pf_metadata *view, const void *data, size_t size,
                                    const void *catalog, size_t catalog_size);
int pf_metadata_get(const pf_metadata *view, uint32_t index, pf_metadata_entry *entry);

#endif
