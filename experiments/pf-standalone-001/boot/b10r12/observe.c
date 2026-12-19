#define _GNU_SOURCE
#include "observe.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/magic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/vfs.h>
#include <unistd.h>

#ifdef R12_TEST
#define PROC "proc"
#define USB "usb"
static unsigned snapshots;
#else
#define PROC "/proc"
#define USB "/sys/bus/usb/devices"
#endif

#define RO (O_RDONLY|O_CLOEXEC|O_NONBLOCK)
#define ENTRIES 64

static bool filesystem(int fd, unsigned magic)
{
#ifdef R12_TEST
    (void)magic;
    return fd>=0;
#else
    struct statfs64 st;
    return fd>=0 && !fstatfs64(fd,&st) && (unsigned)st.f_type==magic;
#endif
}

/* Require EOF inside the budget. Never treat a prefix as a complete field. */
static bool field(int dir, const char *name, char *buf, size_t cap)
{
    int fd=openat(dir,name,RO|O_NOFOLLOW);
    if (fd<0) return false;
    bool ok=false;
    size_t n=0;
    for (unsigned i=0;i<4 && n<cap;i++) {
        ssize_t got=read(fd,buf+n,cap-n);
        if (got<0) break;
        if (!got) {
            ok=n && buf[n-1]=='\n' && !memchr(buf,0,n);
            if (ok) buf[n-1]=0;
            break;
        }
        n+=(size_t)got;
    }
    return !close(fd) && ok;
}

static bool decimal(const char **at, unsigned *out)
{
    const char *p=*at;
    unsigned n=0;
    while (*p>='0' && *p<='9') {
        unsigned d=(unsigned)(*p++-'0');
        if (n>(2147483647u-d)/10) return false;
        n=n*10+d;
    }
    if (p==*at) return false;
    *out=n;
    *at=p;
    return true;
}

static const char *label(const char *name)
{
    static const char *const known[]={"init","linuxrc","busybox","sh","ash","cubevol",
        "rkgame","icube","hcdaemon","hcprojector","mdev"};
    for (unsigned i=0;i<sizeof known/sizeof *known;i++)
        if (!strcmp(name,known[i])) return known[i];
    return "OTHER";
}

/* comm can include whitespace and ')'. Field 22 distinguishes reused PIDs. */
static bool parse_stat(char *buf, unsigned pid, task *t)
{
    const char *p=buf;
    if (!decimal(&p,&t->pid) || t->pid!=pid || strncmp(p," (",2)) return false;
    char *end=strrchr(buf,')');
    if (!end || end<p+2 || end[1]!=' ' || !end[2] || end[3]!=' ') return false;
    *end=0;
    t->label=label(p+2);
    p=end+4;
    if (!decimal(&p,&t->parent) || *p!=' ') return false;
    for (unsigned col=5;col<=22;col++) {
        if (*p++!=' ') return false;
        if (*p=='-' && col!=22) p++;
        const char *first=p;
        while (*p>='0' && *p<='9') p++;
        size_t len=(size_t)(p-first);
        if (!len || len>20 || (*p && *p!=' ')) return false;
        if (col==22) {
            memcpy(t->start,first,len);
            t->start[len]=0;
        }
    }
    return pid<=9999999 && t->parent<=9999999 && pid!=t->parent &&
           (pid==1)==(t->parent==0);
}

static bool read_task(int proc, unsigned pid, task *t)
{
    char path[16], buf[1024];
    snprintf(path,sizeof path,"%u",pid);
    int fd=openat(proc,path,RO|O_DIRECTORY|O_NOFOLLOW);
    if (fd<0) return false;
    bool ok=field(fd,"stat",buf,sizeof buf) && parse_stat(buf,pid,t);
    return !close(fd) && ok;
}

static bool consistent(const task *a, const task *b)
{
    return a->pid==b->pid && a->parent==b->parent &&
           !strcmp(a->label,b->label) && !strcmp(a->start,b->start);
}

static void ancestry(snapshot *s, unsigned pid)
{
    int proc=open(PROC,RO|O_DIRECTORY|O_NOFOLLOW);
    if (proc<0) return;
    if (filesystem(proc,PROC_SUPER_MAGIC)) {
        while (pid && s->depth<LEVELS) {
            for (unsigned i=0;i<s->depth;i++)
                if (pid==s->chain[i].pid) goto changed;
            task *t=&s->chain[s->depth];
            if (!read_task(proc,pid,t)) break;
            s->depth++;
            pid=t->parent;
        }
        for (unsigned i=s->depth;i>0;i--) {
            task check;
            const task *old=&s->chain[i-1];
            if (!read_task(proc,old->pid,&check) || !consistent(old,&check)) goto changed;
        }
        if (!pid) s->ancestry="TO PID 1";
        else if (s->depth) s->ancestry=s->depth==LEVELS?"LIMIT":"PARTIAL";
    }
    if (close(proc)) { s->depth=0; s->ancestry="UNKNOWN"; }
    return;
changed:
    close(proc);
    s->depth=0;
    s->ancestry="UNSTABLE";
}

static bool hexfield(int fd,const char *name,unsigned width,unsigned *value)
{
    char buf[12];
    if (!field(fd,name,buf,sizeof buf) || strlen(buf)!=width) return false;
    unsigned v=0;
    for (unsigned i=0;i<width;i++) {
        char c=buf[i];
        if (c>='0' && c<='9') v=v*16+c-'0';
        else if (c>='a' && c<='f') v=v*16+c-'a'+10;
        else if (c>='A' && c<='F') v=v*16+c-'A'+10;
        else return false;
    }
    *value=v;
    return true;
}

static bool number(int fd,const char *name,unsigned *value)
{
    char buf[16];
    if (!field(fd,name,buf,sizeof buf)) return false;
    const char *p=buf;
    while (*p==' ') p++;
    return decimal(&p,value) && !*p;
}

static bool device_name(const char *p)
{
    unsigned v;
    if (!decimal(&p,&v) || !v || *p++!='-') return false;
    for (;;) {
        if (!decimal(&p,&v) || !v) return false;
        if (*p!='.') return !*p;
        p++;
    }
}

/* Linux sysfs device entries are links. Only follow numeric topology names.
 * The interface driver link itself is inspected without following it. */
static const char *binding(int fd)
{
    char path[256];
    ssize_t n=readlinkat(fd,"driver",path,sizeof path);
    if (n<0) return errno==ENOENT?"NO LINK":"UNKNOWN";
    if (!n || (size_t)n>=sizeof path) return "UNKNOWN";
    path[n]=0;
    char *base=strrchr(path,'/');
    if (!base) return "UNKNOWN";
    if (!strcmp(base+1,"cdc_acm")) return "CDC ACM";
    if (!strcmp(base+1,"usbfs")) return "USBFS";
    return "OTHER";
}

static bool ports(int fd, const char *name, snapshot *s)
{
    unsigned expected;
    if (!number(fd,"bNumInterfaces",&expected) || expected>INTERFACES) return false;
    int child=openat(fd,".",RO|O_DIRECTORY);
    if (child<0) return false;
    DIR *d=fdopendir(child);
    if (!d) { close(child); return false; }
    size_t len=strlen(name);
    bool ok=false;
    for (unsigned i=0;i<128;i++) {
        errno=0;
        struct dirent64 *e=readdir64(d);
        if (!e) { ok=!errno && s->count==expected; break; }
        const char *p=e->d_name;
        if (strncmp(p,name,len) || p[len]!=':') continue;
        p+=len+1;
        unsigned cfg,num;
        if (s->count>=expected || !decimal(&p,&cfg) || *p++!='.' ||
            !decimal(&p,&num) || *p) break;
        int port=openat(fd,e->d_name,RO|O_NOFOLLOW|O_DIRECTORY);
        if (port<0) break;
        interface entry={0};
        bool valid=hexfield(port,"bInterfaceNumber",2,&entry.number) &&
                   entry.number==num && hexfield(port,"bInterfaceClass",2,&entry.cls);
        if (valid) entry.driver=binding(port);
        if (close(port) || !valid) break;
        unsigned pos=s->count;
        while (pos && s->ports[pos-1].number>num) {
            s->ports[pos]=s->ports[pos-1];
            pos--;
        }
        if (pos && s->ports[pos-1].number==num) break;
        s->ports[pos]=entry;
        s->count++;
    }
    return !closedir(d) && ok;
}

static void usb_inventory(snapshot *s)
{
    DIR *d=opendir(USB);
    if (!d) return;
    int root=dirfd(d);
    unsigned matches=0;
    int match=-1;
    char topology[64];
    bool complete=false;
    if (filesystem(root,SYSFS_MAGIC)) for (unsigned i=0;i<ENTRIES;i++) {
        errno=0;
        struct dirent64 *e=readdir64(d);
        if (!e) { complete=!errno; break; }
        const char *name=e->d_name;
        if (!device_name(name)) continue;
        int fd=openat(root,name,RO|O_DIRECTORY);
        if (fd<0) break;
        unsigned vendor,product;
        bool ok=filesystem(fd,SYSFS_MAGIC) && hexfield(fd,"idVendor",4,&vendor) &&
                hexfield(fd,"idProduct",4,&product);
        if (ok && vendor==0x303a && product==0x1001 && ++matches==1) {
            if (strlen(name)>=sizeof topology) { close(fd); break; }
            memcpy(topology,name,strlen(name)+1);
            match=fd;
            continue;
        }
        if (close(fd) || !ok) break;
    }
    if (closedir(d)) complete=false;
    if (match>=0) {
        if (complete && matches==1) {
            unsigned before,after;
            complete=number(match,"devnum",&before) && ports(match,topology,s) &&
                     number(match,"devnum",&after) && before==after;
        }
        if (close(match)) complete=false;
    }
    if (!complete) { s->count=0; return; }
    if (matches!=1) s->count=0;
    s->usb=matches==1?"ONE MATCH":matches?"MULTIPLE":"NO MATCH";
}

void observe(snapshot *s)
{
    *s=(snapshot){.ancestry="UNKNOWN",.usb="UNKNOWN"};
#ifdef R12_TEST
    snapshots++;
    ancestry(s,578);
#else
    ancestry(s,(unsigned)getpid());
#endif
    usb_inventory(s);
}
