#ifndef PF_STOCK_STAT_H
#define PF_STOCK_STAT_H
#if defined(__linux__)
#include <sys/stat.h>
#include <stddef.h>
/* glibc 2.33 introduced public stat64 entry points; the older MIPS
 * O32 ABI exports the versioned __[fl]xstat64 entry points instead.
 * Keep the large-inode layout and both pre/post-open checks. */
#if defined(__mips__) && defined(__GLIBC__) && _MIPS_SIM == _ABIO32
_Static_assert(offsetof(struct stat64,st_mode)==24,"unexpected MIPS O32 stat64 mode offset");
_Static_assert(offsetof(struct stat64,st_rdev)==40,"unexpected MIPS O32 stat64 rdev offset");
_Static_assert(sizeof(((struct stat64 *)0)->st_rdev)==4,"unexpected MIPS O32 stat64 device size");
extern int pf_old_lxstat64(int,const char*,struct stat64*) __attribute__((visibility("default")));
extern int pf_old_fxstat64(int,int,struct stat64*) __attribute__((visibility("default")));
__asm__(".symver pf_old_lxstat64,__lxstat64@GLIBC_2.2");
__asm__(".symver pf_old_fxstat64,__fxstat64@GLIBC_2.2");
/* _STAT_VER_LINUX from the historical MIPS glibc bits/stat.h. */
static inline int pf_lstat64(const char *p,struct stat64 *st){return pf_old_lxstat64(3,p,st);}
static inline int pf_fstat64(int fd,struct stat64 *st){return pf_old_fxstat64(3,fd,st);}
#else
static inline int pf_lstat64(const char *p,struct stat64 *st){return lstat64(p,st);}
static inline int pf_fstat64(int fd,struct stat64 *st){return fstat64(fd,st);}
#endif
#endif
#endif
