/* Reduce procfs to a fixed vocabulary. No command line or mount text escapes. */
#include "snapshot.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int text_file(pf_reader read_file, const char *path, char *buf, size_t cap)
{
    int n = read_file(path, (unsigned char *)buf, cap - 1);
    if (n <= 0 || (size_t)n >= cap || memchr(buf, 0, (size_t)n)) return 0;
    buf[n] = 0;
    return 1;
}

static uint32_t be32(const unsigned char *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void memory_reg(pf_snapshot *out, pf_reader read_file)
{
    unsigned char b[8], a[8];
    if (read_file("/proc/device-tree/#address-cells", b, 4) != 4 || be32(b) != 1 ||
        read_file("/proc/device-tree/#size-cells", b, 4) != 4 || be32(b) != 1) return;
    int n = read_file("/proc/device-tree/memory/reg", b, 8);
    int m = read_file("/proc/device-tree/memory@0/reg", a, 8);
    if (n < 0 && m == 8) memcpy(b, a, 8);
    else if (n != 8 || m >= 0) return;
    if (be32(b) != 0 || !be32(b + 4)) return;
    snprintf(out->value[DT_LENGTH], sizeof out->value[DT_LENGTH], "%08X",
             (unsigned)be32(b + 4));
}

static void memtotal(pf_snapshot *out, const char *s)
{
    if (strncmp(s, "MemTotal:", 9)) return;
    s += 9;
    while (*s == ' ' || *s == '\t') s++;
    unsigned kb = 0;
    while (*s >= '0' && *s <= '9') {
        unsigned digit = (unsigned)(*s++ - '0');
        if (kb > (UINT32_MAX - digit) / 10u) return;
        kb = kb * 10u + digit;
    }
    if (kb && !strncmp(s, " kB\n", 4))
        snprintf(out->value[MEMTOTAL], sizeof out->value[MEMTOTAL], "%u KIB", kb);
}

/* Exact tokens only, no guesses for quoted, repeated or missing parameters. */
static void cmdline(pf_snapshot *out, char *s)
{
    if (strpbrk(s, "\"'\\") || s[strlen(s)-1] != '\n') return;
    unsigned roots = 0, inits = 0;
    for (char *p = s; *p;) {
        p += strspn(p, " \t\n");
        if (!*p) break;
        char *end = p + strcspn(p, " \t\n");
        if (*end) *end++ = 0;
        if (!strcmp(p, "--")) break;
        if (!strncmp(p, "root=", 5)) {
            roots++;
            strcpy(out->value[ROOT_ARG], !p[5] ? "UNKNOWN" : !strcmp(p+5, "/dev/ram0") ? "RAM0" : "OTHER");
        }
        if (!strncmp(p, "init=", 5)) {
            inits++;
            strcpy(out->value[INIT_ARG], !p[5] ? "UNKNOWN" : !strcmp(p+5, "/linuxrc") ? "LINUXRC" : "OTHER");
        }
        p = end;
    }
    if (roots > 1) strcpy(out->value[ROOT_ARG], "MULTIPLE");
    if (inits > 1) strcpy(out->value[INIT_ARG], "MULTIPLE");
}

static const char *root_fs(const char *type)
{
    if (!strcmp(type, "rootfs")) return "ROOTFS";
    if (!strcmp(type, "ramfs")) return "RAMFS";
    if (!strcmp(type, "tmpfs")) return "TMPFS";
    if (!strcmp(type, "ext4")) return "EXT4";
    if (!strcmp(type, "squashfs")) return "SQUASHFS";
    if (!strcmp(type, "overlay")) return "OVERLAY";
    return "OTHER";
}

static int mounts(pf_snapshot *out, char *s)
{
    unsigned roots = 0, cards = 0;
    for (char *next; *s; s = next) {
        next = strchr(s, '\n');
        if (!next) return 0;
        *next++ = 0;
        char *part[6];
        for (int i = 0; i < 6; i++) {
            part[i] = s;
            if (!*s) return 0;
            char *space = strchr(s, ' ');
            if (i == 5) { if (space) return 0; break; }
            if (!space || space == s) return 0;
            *space = 0;
            s = space + 1;
        }
        if (!strcmp(part[1], "/")) {
            roots++;
            strcpy(out->value[ROOT_FS], roots == 1 ? root_fs(part[2]) : "MULTIPLE");
        }
        if (!strcmp(part[1], "/mnt/sdcard")) {
            cards++;
            int noexec = 0;
            for (char *p = part[3]; *p;) {
                size_t len = strcspn(p, ",");
                if (len == 6 && !memcmp(p, "noexec", 6)) noexec = 1;
                p += len;
                if (*p) p++;
            }
            strcpy(out->value[SD_EXEC], cards > 1 ? "MULTIPLE" :
                   noexec ? "PRESENT" : "NOT LISTED");
        }
    }
    return 1;
}

void pf_collect(pf_snapshot *out, pf_reader read_file)
{
    char buf[8193];
    for (int i = 0; i < FIELD_COUNT; i++) strcpy(out->value[i], "UNKNOWN");
    if (text_file(read_file, "/proc/meminfo", buf, sizeof buf)) memtotal(out, buf);
    memory_reg(out, read_file);
    if (text_file(read_file, "/proc/cmdline", buf, sizeof buf)) cmdline(out, buf);
    if (text_file(read_file, "/proc/1/comm", buf, sizeof buf)) {
        const char *name = !strcmp(buf, "init\n") ? "INIT" :
                           !strcmp(buf, "linuxrc\n") ? "LINUXRC" :
                           !strcmp(buf, "busybox\n") ? "BUSYBOX" : "OTHER";
        strcpy(out->value[PID_ONE], name);
    }
    if (text_file(read_file, "/proc/self/mounts", buf, sizeof buf) && !mounts(out, buf)) {
        strcpy(out->value[ROOT_FS], "UNKNOWN");
        strcpy(out->value[SD_EXEC], "UNKNOWN");
    }
}
