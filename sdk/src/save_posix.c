/* Q30b host POSIX save backend: create missing directories and inventory existing saves.
 * Never deletes, renames, truncates or opens a save file (docs/contracts/GAMING_RUNTIME.md). */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_save.h"
#include "storage_internal.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

static pf_save_status errno_status(int error)
{
    if (error == EROFS || error == EACCES || error == EPERM) {
        return PF_SAVE_READ_ONLY;
    }
    return PF_SAVE_IO;
}

static void close_keep_errno(int fd)
{
    int saved = errno;
    if (fd >= 0) {
        close(fd);
    }
    errno = saved;
}

/* The save root itself may be an operator-chosen symlink; it is never created. */
static pf_save_status open_root(const char *save_root, int *fd)
{
    size_t length = save_root ? strlen(save_root) : 0;
    if (!length || length > PF_SAVE_MAX_ROOT || save_root[0] != '/' ||
        (length > 1 && !pf_storage_valid_relative(save_root + 1, length - 1))) {
        return PF_SAVE_INVALID;
    }
    *fd = open(save_root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (*fd >= 0) {
        return PF_SAVE_OK;
    }
    if (errno == ENOENT || errno == ENOTDIR) {
        return PF_SAVE_ROOT_MISSING;
    }
    return errno_status(errno);
}

static int valid_relative(const char *relative)
{
    size_t length = relative ? strlen(relative) : 0;
    return length && length < PF_SAVE_PATH_CAPACITY &&
           pf_storage_valid_relative(relative, length);
}

/* Copies the next component of relative starting at *cursor into name. */
static int next_component(const char *relative, size_t *cursor, char *name)
{
    size_t start = *cursor;
    if (relative[start] == '\0') {
        return 0;
    }
    size_t end = start;
    while (relative[end] != '\0' && relative[end] != '/') {
        end++;
    }
    size_t length = end - start;
    if (length > PF_SAVE_MAX_COMPONENT) {
        length = PF_SAVE_MAX_COMPONENT; /* unreachable for pf_save_path output */
    }
    memcpy(name, relative + start, length);
    name[length] = '\0';
    *cursor = relative[end] == '/' ? end + 1u : end;
    return 1;
}

/* ELOOP: final component is a symlink (O_NOFOLLOW). ENOTDIR: it is not a directory. */
static pf_save_status open_child(int parent, const char *name, int *fd)
{
    *fd = openat(parent, name, DIR_FLAGS);
    if (*fd >= 0) {
        return PF_SAVE_OK;
    }
    if (errno == ELOOP || errno == ENOTDIR || errno == EMLINK) {
        return PF_SAVE_UNSAFE;
    }
    return errno == ENOENT ? PF_SAVE_ROOT_MISSING : errno_status(errno);
}

pf_save_status pf_save_prepare(const char *save_root, const char *relative, unsigned *created)
{
    if (created) {
        *created = 0;
    }
    if (!valid_relative(relative)) {
        return PF_SAVE_INVALID;
    }
    int fd = -1;
    pf_save_status status = open_root(save_root, &fd);
    if (status != PF_SAVE_OK) {
        return status;
    }
    char name[PF_SAVE_MAX_COMPONENT + 1u];
    size_t cursor = 0;
    while (status == PF_SAVE_OK && next_component(relative, &cursor, name)) {
        int child = -1;
        status = open_child(fd, name, &child);
        if (status == PF_SAVE_ROOT_MISSING) {
            if (mkdirat(fd, name, 0700) == 0) {
                if (created) {
                    (*created)++;
                }
            } else if (errno != EEXIST) {
                status = errno_status(errno);
                break;
            }
            status = open_child(fd, name, &child);
            if (status == PF_SAVE_ROOT_MISSING) {
                status = PF_SAVE_IO; /* removed between mkdirat and openat */
            }
        }
        close_keep_errno(fd);
        fd = child;
    }
    close_keep_errno(fd);
    return status;
}

typedef struct {
    pf_save_inventory *inventory;
    uint32_t entries;
} walk_state;

static void add_bytes(pf_save_inventory *inventory, off_t size)
{
    uint64_t value = size > 0 ? (uint64_t)size : 0u;
    inventory->bytes = value > UINT64_MAX - inventory->bytes ? UINT64_MAX
                                                             : inventory->bytes + value;
}

/* Consumes fd. Counts entries below it without following symlinks. */
static pf_save_status walk(int fd, unsigned depth, walk_state *state)
{
    DIR *dir = fdopendir(fd);
    if (!dir) {
        pf_save_status status = errno_status(errno);
        close(fd);
        return status;
    }
    pf_save_status status = PF_SAVE_OK;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) {
                status = errno_status(errno);
            }
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        if (state->entries == PF_SAVE_MAX_ENTRIES) {
            state->inventory->truncated = 1;
            break;
        }
        state->entries++;
        struct stat info;
        if (fstatat(dirfd(dir), entry->d_name, &info, AT_SYMLINK_NOFOLLOW) != 0) {
            status = errno_status(errno);
            break;
        }
        if (S_ISREG(info.st_mode)) {
            state->inventory->files++;
            add_bytes(state->inventory, info.st_size);
        } else if (S_ISDIR(info.st_mode)) {
            state->inventory->directories++;
            if (depth + 1u >= PF_SAVE_MAX_DEPTH) {
                state->inventory->truncated = 1;
                continue;
            }
            int child = openat(dirfd(dir), entry->d_name, DIR_FLAGS);
            if (child < 0) {
                status = errno == ELOOP || errno == ENOTDIR ? PF_SAVE_UNSAFE
                                                            : errno_status(errno);
                break;
            }
            status = walk(child, depth + 1u, state);
            if (status != PF_SAVE_OK) {
                break;
            }
        } else {
            state->inventory->other++;
        }
    }
    closedir(dir);
    return status;
}

pf_save_status pf_save_assess(const char *save_root, const char *relative,
                              pf_save_presence *presence, pf_save_inventory *inventory)
{
    if (presence) {
        *presence = PF_SAVE_ABSENT;
    }
    if (inventory) {
        memset(inventory, 0, sizeof *inventory);
    }
    if (!presence || !inventory || !valid_relative(relative)) {
        return PF_SAVE_INVALID;
    }
    int fd = -1;
    pf_save_status status = open_root(save_root, &fd);
    if (status != PF_SAVE_OK) {
        return status;
    }
    char name[PF_SAVE_MAX_COMPONENT + 1u];
    size_t cursor = 0;
    while (next_component(relative, &cursor, name)) {
        int child = -1;
        status = open_child(fd, name, &child);
        close_keep_errno(fd);
        if (status == PF_SAVE_ROOT_MISSING) {
            return PF_SAVE_OK; /* game directory absent: nothing to preserve yet */
        }
        if (status != PF_SAVE_OK) {
            return status;
        }
        fd = child;
    }
    pf_save_inventory found;
    memset(&found, 0, sizeof found);
    walk_state state = {&found, 0};
    status = walk(fd, 0, &state);
    if (status != PF_SAVE_OK) {
        return status;
    }
    *inventory = found;
    *presence = found.files || found.directories || found.other ? PF_SAVE_PRESENT
                                                                : PF_SAVE_EMPTY;
    return PF_SAVE_OK;
}
