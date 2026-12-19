#define _GNU_SOURCE
#include "observe.h"
#include "digest.h"
#include "factory.h"
#include "stock_stat.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/vfs.h>
#include <unistd.h>

#define LIMIT (128*1024)
#define PATH_FLAGS (O_PATH | O_NONBLOCK | O_CLOEXEC)
#define READ_FLAGS (O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOATIME)

static const char *filesystem(int fd)
{
    struct statfs64 st;
    if (fstatfs64(fd, &st)) return "UNKNOWN";
    switch ((uint32_t)st.f_type) {
    case 0x858458f6: return "RAMFS";
    case 0x01021994: return "TMPFS";
    case 0x4d44: return "FAT";
    case 0xef53: return "EXT";
    case 0x794c7630: return "OVERLAY";
    case 0x73717368: return "SQUASHFS";
    default: return "OTHER";
    }
}

/* Read the mount ID of the actual descriptor. No path-prefix inference.
 * A zero return means missing, truncated, ambiguous or malformed. */
static uint32_t parse_id(char *buf)
{
    uint32_t id=0;
    for (char *p=buf; *p;) {
        char *end=strchr(p,'\n');
        if (!end) return 0;
        if (!strncmp(p,"mnt_id:",7)) {
            if (id) return 0;
            p+=7;
            while (*p==' ' || *p=='\t') ++p;
            for (;p<end;++p) {
                unsigned v=(unsigned)(*p-'0');
                if (v>9 || id>(UINT32_MAX-v)/10) return 0;
                id=id*10+v;
            }
            if (!id) return 0;
        }
        p=end+1;
    }
    return id;
}

static uint32_t mount_id(int target)
{
    char path[48], buf[1025];
    int n=snprintf(path,sizeof path,"/proc/self/fdinfo/%d",target);
    if (n<=0 || (size_t)n>=sizeof path) return 0;
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if (fd<0) return 0;
    size_t used=0;
    uint32_t id=0;
    for (unsigned i=0; i<8 && used<sizeof buf; ++i) {
        ssize_t got=read(fd,buf+used,sizeof buf-used);
        if (got<0) break;
        if (!got) {
            buf[used]=0;
            id=parse_id(buf);
            break;
        }
        if (memchr(buf+used,0,(size_t)got)) break;
        used+=(size_t)got;
    }
    return close(fd) ? 0 : id;
}

static enum mount_ref relation(uint32_t root, uint32_t file)
{
    if (!root || !file) return UNKNOWN;
    return root==file ? ROOT : OTHER;
}

static int stable(const struct stat64 *a, const struct stat64 *b)
{
    return S_ISREG(b->st_mode) && a->st_dev==b->st_dev && a->st_ino==b->st_ino &&
        a->st_size==b->st_size && a->st_mtim.tv_sec==b->st_mtim.tv_sec &&
        a->st_mtim.tv_nsec==b->st_mtim.tv_nsec && a->st_ctim.tv_sec==b->st_ctim.tv_sec &&
        a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}

static enum result compare(int fd, const struct stat64 *before, const char *expected)
{
    struct stat64 st;
    if (pf_fstat64(fd,&st) || !stable(before,&st)) return UNREADABLE;
    digest d;
    begin_digest(&d);
    unsigned char block[2048];
    for (unsigned i=0; i<128; ++i) {
        ssize_t n=read(fd,block,sizeof block);
        if (n<0 || (size_t)n>LIMIT-d.bytes) return UNREADABLE;
        if (!n) {
            if (d.bytes!=before->st_size || pf_fstat64(fd,&st) || !stable(before,&st))
                return UNREADABLE;
            return matches(&d,expected) ? MATCH : DIFFERENT;
        }
        feed(&d,block,(size_t)n);
    }
    return UNREADABLE;
}

static observation inspect(int parent, const char *name, const char *expected, uint32_t root)
{
    observation o={UNREADABLE,UNKNOWN,"UNKNOWN"};
    /* Pin the leaf without activating a device, then open that same regular
     * inode through our own descriptor. Never follow a script symlink. */
    int pin=openat(parent,name,PATH_FLAGS|O_NOFOLLOW);
    if (pin<0) {
        if (errno==ENOENT) o.result=MISSING;
        return o;
    }
    struct stat64 st;
    if (!pf_fstat64(pin,&st) && S_ISREG(st.st_mode)) {
        o.fs=filesystem(pin);
        o.mount=relation(root,mount_id(pin));
        char path[48];
        int n=snprintf(path,sizeof path,"/proc/self/fd/%d",pin);
        if (st.st_size>=0 && st.st_size<=LIMIT && n>0 && (size_t)n<sizeof path) {
            int fd=open(path,READ_FLAGS);
            if (fd>=0) {
                o.result=compare(fd,&st,expected);
                if (close(fd)) o.result=UNREADABLE;
            }
        }
    }
    if (close(pin)) o.result=UNREADABLE;
    return o;
}

#ifdef R6_TEST
#define PID_ROOT "fixture"
unsigned snapshots;
#else
#define PID_ROOT "/proc/1/root"
#endif

/* An unavailable PID 1 root never becomes a missing-file report. */
static void collect(snapshot *s, const char expected[3][65])
{
    *s=(snapshot){.root_fs="UNKNOWN"};
    for (unsigned i=0; i<3; ++i) s->files[i].fs="UNKNOWN";
    int root=open(PID_ROOT,PATH_FLAGS|O_DIRECTORY);
    if (root<0) return;
    s->root_fs=filesystem(root);
    uint32_t id=mount_id(root);
    int flags=PATH_FLAGS|O_NOFOLLOW|O_DIRECTORY;
    int etc=openat(root,"etc",flags);
    int failed=0;
    if (etc<0) {
        if (errno==ENOENT)
            for (unsigned i=0; i<3; ++i) s->files[i].result=MISSING;
    } else {
        s->files[0]=inspect(etc,"inittab",expected[0],id);
        int init=openat(etc,"init.d",flags);
        if (init<0) {
            if (errno==ENOENT) s->files[1].result=s->files[2].result=MISSING;
        } else {
            s->files[1]=inspect(init,"rcS",expected[1],id);
            s->files[2]=inspect(init,"rcK",expected[2],id);
            if (close(init)) failed=1;
        }
        if (close(etc)) failed=1;
    }
    if (close(root) || failed)
        for (unsigned i=0; i<3; ++i) s->files[i].result=UNREADABLE;
}

void observe(snapshot *s)
{
#ifdef R6_TEST
    ++snapshots;
#endif
    collect(s,factory);
}
