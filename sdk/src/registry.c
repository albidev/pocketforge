#include "pf_registry.h"
#include "storage_internal.h"
#include <string.h>

/* Byte offsets in one PFA1 record. All fields are unaligned. */
enum { DIRECTORY = 4, ID = 260, NAME = 389, VERSION = 518, ENTRYPOINT = 583 };

static int digit(char c) {
    return c >= '0' && c <= '9';
}

static int lower(char c) {
    return c >= 'a' && c <= 'z';
}

static int reserved(const char *id, size_t size) {
    if (size == 3) {
        return !strncmp(id, "con", 3) || !strncmp(id, "prn", 3) ||
               !strncmp(id, "aux", 3) || !strncmp(id, "nul", 3);
    }
    return size == 4 && digit(id[3]) && (!strncmp(id, "com", 3) || !strncmp(id, "lpt", 3));
}

static int valid_id(const char *id) {
    const char *segment = id;
    for (const char *p = id; ; ++p) {
        if (*p == '.' || !*p) {
            size_t length = (size_t)(p - segment);
            if (!length || length > 63 || *segment == '-' || p[-1] == '-') {
                return 0;
            }
            if (segment == id && reserved(id, length)) {
                return 0;
            }
            if (!*p) {
                return segment != id;
            }
            segment = p + 1;
        } else if (!lower(*p) && !digit(*p) && *p != '-') {
            return 0;
        }
    }
}

/* SemVer core numbers and dot-separated prerelease/build identifiers, without conversion
 * to machine integers (a legal 64-byte version may contain larger numeric components). */
static int identifiers(const char **cursor, int prerelease) {
    const char *p = *cursor;
    do {
        const char *start = ++p;
        int numeric = 1;
        while (digit(*p) || lower(*p) || (*p >= 'A' && *p <= 'Z') || *p == '-') {
            if (!digit(*p)) {
                numeric = 0;
            }
            ++p;
        }
        if (p == start || (prerelease && numeric && *start == '0' && p - start > 1)) {
            return 0;
        }
    } while (*p == '.');
    *cursor = p;
    return 1;
}

static int valid_version(const char *p) {
    for (unsigned i = 0; i < 3; ++i) {
        if (i && *p++ != '.') {
            return 0;
        }
        if (!digit(*p) || (*p == '0' && digit(p[1]))) {
            return 0;
        }
        do {
            ++p;
        } while (digit(*p));
    }
    if (*p == '-' && !identifiers(&p, 1)) {
        return 0;
    }
    if (*p == '+' && !identifiers(&p, 0)) {
        return 0;
    }
    return !*p;
}

static void unpack(const unsigned char *r, pf_registry_entry *entry) {
    entry->directory = (const char *)r + DIRECTORY;
    entry->id = (const char *)r + ID;
    entry->name = (const char *)r + NAME;
    entry->version = (const char *)r + VERSION;
    entry->entrypoint = (const char *)r + ENTRYPOINT;
    entry->state = r[0];
    entry->reason = r[1];
    entry->required = (uint16_t)(r[2] | ((uint16_t)r[3] << 8));
}

static int padded(const unsigned char *r, size_t size) {
    const unsigned char *end = r + size;
    const unsigned char *p = memchr(r, 0, size);
    if (!p) {
        return 0;
    }
    while (++p < end) {
        if (*p) {
            return 0;
        }
    }
    return 1;
}

static int valid_pair(const pf_registry_entry *e) {
    switch (e->state) {
    case PF_APP_OK:
        return e->reason == PF_REASON_NONE;
    case PF_APP_DISABLED:
        return e->reason == PF_REASON_MARKER;
    case PF_APP_INCOMPATIBLE:
        return e->reason == PF_REASON_ABI_INCOMPATIBLE ||
               e->reason == PF_REASON_RUNTIME_INCOMPATIBLE;
    case PF_APP_INVALID:
        return e->reason >= PF_REASON_FILE_READ &&
               e->reason <= PF_REASON_CAPABILITY_UNKNOWN_REQUIRED;
    case PF_APP_ID_MISMATCH:
        return e->reason == PF_REASON_ID_MISMATCH;
    case PF_APP_DUPLICATE:
        return e->reason == PF_REASON_DUPLICATE;
    default:
        return 0;
    }
}

static int valid_row(const unsigned char *r, const char *previous) {
    static const unsigned offsets[] = {DIRECTORY, ID, NAME, VERSION, ENTRYPOINT,
                                       PF_REGISTRY_RECORD_SIZE};
    pf_registry_entry e;
    for (size_t i = 1; i < sizeof offsets / sizeof offsets[0]; ++i) {
        if (!padded(r + offsets[i - 1], offsets[i] - offsets[i - 1])) {
            return 0;
        }
    }
    unpack(r, &e);
    if (strcmp(e.directory, previous) <= 0 || *e.directory == '.' || strchr(e.directory, '/')) {
        return 0;
    }
    if (!valid_pair(&e) || e.required > 511u) {
        return 0;
    }
    if (e.state == PF_APP_INVALID) {
        return !*e.id && !*e.name && !*e.version && !*e.entrypoint && !e.required;
    }
    if (e.state != PF_APP_DUPLICATE) {
        int matches = strcmp(e.directory, e.id) == 0;
        if (matches == (e.state == PF_APP_ID_MISMATCH)) {
            return 0;
        }
    }
    return valid_id(e.id) && *e.name && pf_storage_valid_utf8((const unsigned char *)e.name,
           strlen(e.name)) && valid_version(e.version) &&
           pf_storage_valid_relative(e.entrypoint, strlen(e.entrypoint));
}

static const unsigned char *record(const unsigned char *data, uint32_t index) {
    return data + 8 + PF_REGISTRY_RECORD_SIZE * index;
}

pf_registry_status pf_registry_open(pf_registry *view, const void *data, size_t length) {
    const unsigned char *p = data;
    if (!view) {
        return PF_REGISTRY_INVALID;
    }
    *view = (pf_registry){0};
    if (!p || length < 4 || memcmp(p, "PFA", 3)) {
        return PF_REGISTRY_INVALID;
    }
    if (p[3] != 1) {
        return PF_REGISTRY_VERSION;
    }
    if (length < 8) {
        return PF_REGISTRY_INVALID;
    }
    uint32_t count = (uint32_t)p[4] | (uint32_t)p[5] << 8 |
                     (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24;
    if (count > PF_REGISTRY_MAX_APPS || length != 8 + count * PF_REGISTRY_RECORD_SIZE) {
        return PF_REGISTRY_INVALID;
    }
    const char *previous = "";
    for (uint32_t i = 0; i < count; ++i) {
        const unsigned char *r = record(p, i);
        if (!valid_row(r, previous)) {
            return PF_REGISTRY_INVALID;
        }
        previous = (const char *)r + DIRECTORY;
    }
    /* All strings are now bounded and terminated. Check every claimant, including the first. */
    for (uint32_t i = 0; i < count; ++i) {
        const unsigned char *r = record(p, i);
        if (r[0] == PF_APP_INVALID) {
            continue;
        }
        int duplicate = 0;
        for (uint32_t j = 0; j < count; ++j) {
            if (i != j && !strcmp((const char *)r + ID, (const char *)record(p, j) + ID)) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate != (r[0] == PF_APP_DUPLICATE)) {
            return PF_REGISTRY_INVALID;
        }
    }
    view->data = p;
    view->count = count;
    return PF_REGISTRY_OK;
}

int pf_registry_get(const pf_registry *view, uint32_t index, pf_registry_entry *entry) {
    if (!view || !entry || index >= view->count) {
        return 0;
    }
    unpack(record(view->data, index), entry);
    return 1;
}
