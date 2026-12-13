/* Q30b save directory derivation. Portable C11: no file calls (GAMING_RUNTIME.md). */
#include "pf_save.h"
#include "pf_catalog.h"
#include "storage_internal.h"
#include <string.h>

/* Raw bytes are lowercase ASCII letters, digits, '_', '-' and interior dots. A dot that
 * starts or ends a name is encoded so that no filesystem strips or hides it. Every other
 * byte, including uppercase letters, is encoded, so case-insensitive and normalizing
 * filesystems still give every game its own directory. */
static int raw_byte(unsigned char c, size_t index, size_t length)
{
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
        return 1;
    }
    return c == '.' && index > 0 && index + 1 < length;
}

static size_t encoded_length(const char *name, size_t length)
{
    size_t total = 0;
    for (size_t i = 0; i < length; i++) {
        total += raw_byte((unsigned char)name[i], i, length) ? 1u : 3u;
    }
    return total;
}

typedef struct {
    char *out;
    size_t limit; /* bytes available before the terminating NUL */
    size_t used;
} path_writer;

static pf_save_status append_bytes(path_writer *writer, const char *bytes, size_t length)
{
    if (length > writer->limit - writer->used) {
        return PF_SAVE_LIMIT;
    }
    memcpy(writer->out + writer->used, bytes, length);
    writer->used += length;
    return PF_SAVE_OK;
}

/* Appends "/" and one encoded name, plus the leaf suffix when leaf is set. */
static pf_save_status append_name(path_writer *writer, const char *name, size_t length,
                                  int leaf)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t suffix = leaf ? sizeof PF_SAVE_LEAF_SUFFIX - 1u : 0u;
    size_t encoded = encoded_length(name, length) + suffix;
    size_t separator = writer->used && writer->out[writer->used - 1u] != '/';
    if (encoded > PF_SAVE_MAX_COMPONENT || encoded + separator > writer->limit - writer->used) {
        return PF_SAVE_LIMIT;
    }
    if (separator) {
        writer->out[writer->used++] = '/';
    }
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)name[i];
        if (raw_byte(c, i, length)) {
            writer->out[writer->used++] = (char)c;
        } else {
            writer->out[writer->used++] = '%';
            writer->out[writer->used++] = hex[c >> 4];
            writer->out[writer->used++] = hex[c & 15u];
        }
    }
    return append_bytes(writer, PF_SAVE_LEAF_SUFFIX, suffix);
}

static int valid_root_id(const char *id)
{
    size_t length = 0;
    while (length <= 32u && id[length] != '\0') {
        length++;
    }
    if (!length || length > 32u) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        char c = id[i];
        int alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!alnum && (i == 0 || (c != '.' && c != '_' && c != '-'))) {
            return 0;
        }
    }
    return 1;
}

static int valid_save_root(const char *root, size_t length)
{
    return root && length && length <= PF_SAVE_MAX_ROOT && root[0] == '/' &&
           (length == 1 || pf_storage_valid_relative(root + 1, length - 1));
}

pf_save_status pf_save_path(const char *save_root, size_t save_root_length,
                            const char *rom_root_id, uint32_t system, const char *relative,
                            size_t relative_length, char *out, size_t capacity,
                            size_t *relative_offset)
{
    if (relative_offset) {
        *relative_offset = 0;
    }
    if (!out || !capacity) {
        return PF_SAVE_INVALID;
    }
    out[0] = '\0';
    const char *id = rom_root_id ? rom_root_id : "main";
    if (!valid_save_root(save_root, save_root_length) || !valid_root_id(id) ||
        system >= PF_CATALOG_SYSTEM_COUNT ||
        !pf_storage_valid_relative(relative, relative_length)) {
        return PF_SAVE_INVALID;
    }
    size_t limit = capacity < PF_SAVE_PATH_CAPACITY ? capacity : PF_SAVE_PATH_CAPACITY;
    path_writer writer = {out, limit - 1u, 0};
    pf_save_status status = append_bytes(&writer, save_root, save_root_length);
    size_t offset = writer.used + (save_root_length > 1u);
    if (status == PF_SAVE_OK) {
        status = append_name(&writer, id, strlen(id), 0);
    }
    const char *key = pf_catalog_system_key(system);
    if (status == PF_SAVE_OK) {
        status = append_name(&writer, key, strlen(key), 0);
    }
    size_t start = 0;
    for (size_t i = 0; status == PF_SAVE_OK && i <= relative_length; i++) {
        if (i == relative_length || relative[i] == '/') {
            status = append_name(&writer, relative + start, i - start, i == relative_length);
            start = i + 1u;
        }
    }
    if (status != PF_SAVE_OK) {
        out[0] = '\0';
        return status;
    }
    out[writer.used] = '\0';
    if (relative_offset) {
        *relative_offset = offset;
    }
    return PF_SAVE_OK;
}

const char *pf_save_status_name(pf_save_status status)
{
    static const char *const names[PF_SAVE_STATUS_COUNT] = {
        "OK", "INVALID", "LIMIT", "ROOT_MISSING", "UNSAFE", "READ_ONLY", "IO"
    };
    return (unsigned)status < PF_SAVE_STATUS_COUNT ? names[status] : "INVALID";
}
