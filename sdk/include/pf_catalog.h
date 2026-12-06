#ifndef PF_CATALOG_H
#define PF_CATALOG_H
#include <stdint.h>
#include <stdio.h>
/* PFC1 reader. Wire contract: docs/contracts/PFC1.md. All integers are
 * little-endian uint32. System IDs are frozen and append-only. */
#define PF_CATALOG_HEADER_SIZE 16u
#define PF_CATALOG_RECORD_SIZE 16u
#define PF_CATALOG_MAX_BYTES 0x7fffffffu
/* Longest title/path in bytes excluding NUL; valid strings fit a 1024-byte buffer. */
#define PF_CATALOG_MAX_STRING 1023u
typedef enum {
    PF_SYSTEM_ARCADE=0, PF_SYSTEM_ATARI=1, PF_SYSTEM_GAMEGEAR=2, PF_SYSTEM_GB=3,
    PF_SYSTEM_GBA=4, PF_SYSTEM_GBC=5, PF_SYSTEM_MEGADRIVE=6, PF_SYSTEM_NES=7,
    PF_SYSTEM_NGPC=8, PF_SYSTEM_PCE=9, PF_SYSTEM_PS1=10, PF_SYSTEM_SMS=11,
    PF_SYSTEM_SNES=12, PF_SYSTEM_WONDERSWAN=13,
    PF_CATALOG_SYSTEM_COUNT=14
} pf_system_id;
typedef enum {
    PF_RANK_ENGLISH=0, PF_RANK_ENGLISH_REGION=1, PF_RANK_UNKNOWN=2,
    PF_RANK_OTHER_LANGUAGE=3, PF_CATALOG_RANK_COUNT=4
} pf_rank;
/* First violation found by pf_catalog_open_status. Values are stable. */
typedef enum {
    PF_CATALOG_OK=0, PF_CATALOG_ERR_IO=1, PF_CATALOG_ERR_HEADER=2, PF_CATALOG_ERR_LAYOUT=3,
    PF_CATALOG_ERR_RECORD=4, PF_CATALOG_ERR_ORDER=5, PF_CATALOG_ERR_OFFSET=6,
    PF_CATALOG_ERR_STRING=7, PF_CATALOG_ERR_UTF8=8, PF_CATALOG_ERR_PATH=9, PF_CATALOG_ERR_POOL=10
} pf_catalog_status;
typedef struct { FILE *file; uint32_t count, pool, size; } pf_catalog;
typedef struct { uint32_t system, rank, title, path; } pf_game;
/* Opens and fully validates a catalog in one streaming pass (header, layout,
 * record ranges, contiguous sorted (system, rank) groups, canonical string
 * offsets, string length, strict UTF-8, safe relative paths, no unreferenced
 * pool bytes). On failure the catalog is closed and zeroed. */
pf_catalog_status pf_catalog_open_status(pf_catalog *c,const char *path);
/* Returns 1 when pf_catalog_open_status returns PF_CATALOG_OK. */
int pf_catalog_open(pf_catalog *c,const char *path);
/* Short stable lowercase name for a status ("ok", "header", ...). */
const char *pf_catalog_status_name(pf_catalog_status status);
void pf_catalog_close(pf_catalog *c);
/* Returns 1 when the record exists and its system, rank and offsets are in range. */
int pf_catalog_get(pf_catalog *c,uint32_t index,pf_game *g);
/* Copies the NUL-terminated pool string at offset. Returns 0 (and sets out to
 * "") when out of range, unterminated within the pool, or longer than capacity-1. */
int pf_catalog_string(pf_catalog *c,uint32_t offset,char *out,size_t capacity);
/* Stable lowercase key for a frozen system ID (matches Python SYSTEM_IDS), or NULL. */
const char *pf_catalog_system_key(uint32_t system);
#endif
