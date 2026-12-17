#ifndef PF_B09_SNAPSHOT_H
#define PF_B09_SNAPSHOT_H

#include <stddef.h>

enum pf_field { MEMTOTAL, DT_LENGTH, ROOT_ARG, INIT_ARG, PID_ONE, ROOT_FS, SD_EXEC, FIELD_COUNT };
typedef struct { char value[FIELD_COUNT][18]; } pf_snapshot;

/* Returns a complete file, or -1 on failure / oversize. */
typedef int (*pf_reader)(const char *path, unsigned char *data, size_t limit);
void pf_collect(pf_snapshot *out, pf_reader read_file);

#endif
