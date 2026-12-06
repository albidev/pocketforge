#ifndef PF_STORAGE_HOOKS_H
#define PF_STORAGE_HOOKS_H
/* Test seam for sdk/src/storage.c, not part of the public SDK: tests replace the
 * syscalls of the atomic-write path to assert their order and inject failures. */
#include <sys/types.h>
typedef struct {
    int (*mkstemp)(char *pattern);
    ssize_t (*write)(int fd,const void *data,size_t length);
    int (*fsync)(int fd);
    int (*rename)(const char *from,const char *to);
    int (*open_dir)(const char *path);
} pf_storage_ops;
/* Replaces the operations; NULL restores the real syscalls. */
void pf_storage_set_ops(const pf_storage_ops *ops);
#endif
