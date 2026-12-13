#include "pf_emulator.h"
#include "storage_internal.h"
#include <string.h>

/* A NULL cursor means exhausted. A non-NULL empty cursor yields a final empty field. */
static pf_emulator_span take(pf_emulator_span *cursor, char separator)
{
    pf_emulator_span field = *cursor;
    const char *end = memchr(field.data, separator, field.length);
    if (end) {
        field.length = (size_t)(end - field.data);
        cursor->data = end + 1;
        cursor->length -= field.length + 1;
    } else {
        *cursor = (pf_emulator_span){0};
    }
    return field;
}

static int equals(pf_emulator_span field, const char *literal)
{
    return field.length == strlen(literal) && memcmp(field.data, literal, field.length) == 0;
}

static pf_emulator_status parse_row(pf_emulator_map *map, pf_emulator_span row)
{
    pf_emulator_span key = take(&row, '\t');
    if (!row.data) {
        return PF_EMULATOR_CORRUPT;
    }
    pf_emulator_span executable = take(&row, '\t');
    if (!row.data) {
        return PF_EMULATOR_CORRUPT;
    }
    pf_emulator_span core = take(&row, '\t');
    unsigned system = 0;
    while (system < PF_CATALOG_SYSTEM_COUNT && !equals(key, pf_catalog_system_key(system))) {
        system++;
    }
    if (system == PF_CATALOG_SYSTEM_COUNT) {
        return PF_EMULATOR_UNKNOWN_SYSTEM;
    }
    pf_emulator_entry *entry = &map->entries[system];
    if (entry->count) {
        return PF_EMULATOR_DUPLICATE;
    }
    if (!pf_storage_valid_relative(executable.data, executable.length) ||
        (core.length && !pf_storage_valid_relative(core.data, core.length))) {
        return PF_EMULATOR_CORRUPT;
    }
    entry->executable = executable;
    entry->core = core;
    int has_rom = 0;
    int has_core = 0;
    while (row.data) {
        pf_emulator_span arg = take(&row, '\t');
        if (entry->count == PF_EMULATOR_MAX_ARGC - 1 || arg.length > PF_EMULATOR_MAX_TOKEN) {
            return PF_EMULATOR_LIMIT;
        }
        if (!arg.length) {
            return PF_EMULATOR_CORRUPT;
        }
        has_rom |= equals(arg, "{rom}");
        has_core |= equals(arg, "{core}");
        entry->args[entry->count++] = arg;
    }
    if (!has_rom || has_core != (core.length != 0)) {
        return PF_EMULATOR_CORRUPT;
    }
    return PF_EMULATOR_OK;
}

pf_emulator_status pf_emulator_parse(pf_emulator_map *map, const char *data, size_t length)
{
    if (!map) {
        return PF_EMULATOR_INVALID;
    }
    memset(map, 0, sizeof(*map));
    if (!data) {
        return PF_EMULATOR_INVALID;
    }
    size_t start = length >= 3 && memcmp(data, "\xef\xbb\xbf", 3) == 0 ? 3 : 0;
    if (length - start < 7 || memcmp(data + start, "PFEM ", 5)) {
        return PF_EMULATOR_CORRUPT;
    }
    size_t digit = start + 5;
    if (data[digit] < '1' || data[digit] > '9') {
        return PF_EMULATOR_CORRUPT;
    }
    size_t end = digit + 1;
    while (end < length && data[end] >= '0' && data[end] <= '9') {
        end++;
    }
    size_t newline = end;
    if (newline < length && data[newline] == '\r') {
        newline++;
    }
    if (newline == length || data[newline] != '\n') {
        return PF_EMULATOR_CORRUPT;
    }
    if (end != digit + 1 || data[digit] != '1') {
        return PF_EMULATOR_UNSUPPORTED;
    }
    if (length > PF_EMULATOR_MAX_FILE) {
        return PF_EMULATOR_LIMIT;
    }
    if (start || data[length - 1] != '\n' || memchr(data, '\r', length) ||
        memchr(data, 0, length) ||
        !pf_storage_valid_utf8((const unsigned char *)data, length)) {
        return PF_EMULATOR_CORRUPT;
    }
    pf_emulator_span rows = {data + 7, length - 7};
    while (rows.length) {
        pf_emulator_status status = parse_row(map, take(&rows, '\n'));
        if (status != PF_EMULATOR_OK) {
            memset(map, 0, sizeof(*map));
            return status;
        }
    }
    return PF_EMULATOR_OK;
}

pf_emulator_status pf_emulator_lookup(const pf_emulator_map *map, uint32_t system,
                                      const pf_emulator_entry **entry)
{
    if (!entry) {
        return PF_EMULATOR_INVALID;
    }
    *entry = NULL;
    if (!map) {
        return PF_EMULATOR_INVALID;
    }
    if (system >= PF_CATALOG_SYSTEM_COUNT) {
        return PF_EMULATOR_UNKNOWN_SYSTEM;
    }
    if (!map->entries[system].count) {
        return PF_EMULATOR_NO_ADAPTER;
    }
    *entry = &map->entries[system];
    return PF_EMULATOR_OK;
}

static int valid_root(pf_emulator_span root)
{
    return root.data && root.length && root.length <= PF_EMULATOR_MAX_ROOT &&
           root.data[0] == '/' && (root.length == 1 ||
           pf_storage_valid_relative(root.data + 1, root.length - 1));
}

/* All spans have already passed their length bounds, so their sum fits size_t. */
static int append(pf_emulator_plan *plan, size_t *used, pf_emulator_span root,
                  pf_emulator_span value)
{
    size_t separator = root.length > 1;
    size_t needed = root.length + separator + value.length + 1;
    if (needed > sizeof(plan->storage) - *used) {
        return 0;
    }
    char *start = plan->storage + *used;
    plan->argv[plan->argc++] = start;
    if (root.length) {
        memcpy(start, root.data, root.length);
    }
    if (separator) {
        start[root.length] = '/';
    }
    memcpy(start + root.length + separator, value.data, value.length);
    start[needed - 1] = '\0';
    *used += needed;
    return 1;
}

pf_emulator_status pf_emulator_build(const pf_emulator_map *map, uint32_t system,
                                     pf_emulator_span emulator_root, pf_emulator_span rom_root,
                                     pf_emulator_span relative, pf_emulator_plan *plan)
{
    if (!plan) {
        return PF_EMULATOR_INVALID;
    }
    memset(plan, 0, sizeof(*plan));
    const pf_emulator_entry *entry;
    pf_emulator_status status = pf_emulator_lookup(map, system, &entry);
    if (status != PF_EMULATOR_OK) {
        return status;
    }
    return pf_emulator_build_entry(entry, emulator_root, rom_root, relative, plan);
}

pf_emulator_status pf_emulator_build_entry(const pf_emulator_entry *entry,
                                           pf_emulator_span emulator_root,
                                           pf_emulator_span rom_root, pf_emulator_span relative,
                                           pf_emulator_plan *plan)
{
    if (!plan) {
        return PF_EMULATOR_INVALID;
    }
    memset(plan, 0, sizeof(*plan));
    if (!entry) {
        return PF_EMULATOR_INVALID;
    }
    if (!entry->count) {
        return PF_EMULATOR_NO_ADAPTER;
    }
    if (!valid_root(emulator_root) || !valid_root(rom_root) ||
        !pf_storage_valid_relative(relative.data, relative.length)) {
        return PF_EMULATOR_INVALID;
    }
    size_t used = 0;
    for (size_t i = 0; i <= entry->count; i++) {
        pf_emulator_span root = {0};
        pf_emulator_span value;
        if (i == 0) {
            root = emulator_root;
            value = entry->executable;
        } else {
            value = entry->args[i - 1];
            if (equals(value, "{rom}")) {
                root = rom_root;
                value = relative;
            } else if (equals(value, "{core}")) {
                root = emulator_root;
                value = entry->core;
            }
        }
        if (!append(plan, &used, root, value)) {
            memset(plan, 0, sizeof(*plan));
            return PF_EMULATOR_LIMIT;
        }
    }
    memcpy(plan->cwd, emulator_root.data, emulator_root.length);
    return PF_EMULATOR_OK;
}
