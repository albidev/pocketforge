#ifndef PF_STORAGE_INTERNAL_H
#define PF_STORAGE_INTERNAL_H
/* Shared by sdk/src/storage_id.c and sdk/src/storage.c; not part of the public SDK. */
#include <stddef.h>
int pf_storage_valid_utf8(const unsigned char *s, size_t length);
/* Relative path under a root: UTF-8, no empty, "." or ".." segment, no '\\' or ':'. */
int pf_storage_valid_relative(const char *path,size_t length);
#endif
