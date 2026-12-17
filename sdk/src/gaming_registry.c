/* Q30a emulator registry. Portable C11: no file calls (docs/contracts/GAMING_RUNTIME.md). */
#include "pf_gaming_registry.h"
#include "pf_emulator_meta.h"
#include "storage_internal.h"
#include <string.h>

/* Length of a NUL-terminated string, or limit + 1 when no NUL occurs within limit bytes. */
static size_t bounded_length(const char *text, size_t limit)
{
    size_t length = 0;
    while (length <= limit && text[length] != '\0') {
        length++;
    }
    return length;
}

static int id_byte(char c, int first)
{
    int alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    return alnum || (!first && (c == '.' || c == '_' || c == '-'));
}

static int valid_id(const char *id)
{
    if (!id) {
        return 0;
    }
    size_t length = bounded_length(id, PF_EMU_MAX_ID);
    if (!length || length > PF_EMU_MAX_ID) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        if (!id_byte(id[i], i == 0)) {
            return 0;
        }
    }
    return 1;
}

static int valid_extension(const char *extension)
{
    if (!extension) {
        return 0;
    }
    size_t length = bounded_length(extension, PF_EMU_MAX_EXTENSION);
    if (!length || length > PF_EMU_MAX_EXTENSION) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        char c = extension[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) {
            return 0;
        }
    }
    return 1;
}

static int valid_resources(unsigned resources)
{
    return resources && !(resources & ~(unsigned)PF_RUNTIME_RES_ALL);
}

static int valid_root(pf_emulator_span root)
{
    return root.data && root.length && root.length <= PF_EMULATOR_MAX_ROOT &&
           root.data[0] == '/' &&
           (root.length == 1 || pf_storage_valid_relative(root.data + 1, root.length - 1));
}

static const pf_emu_record *find_id(const pf_emu_registry *registry, const char *id)
{
    for (size_t i = 0; i < registry->count; i++) {
        if (strcmp(registry->records[i].id, id) == 0) {
            return &registry->records[i];
        }
    }
    return NULL;
}

pf_emu_status pf_emu_registry_init(pf_emu_registry *registry, pf_emu_abi host_abi,
                                   unsigned available_resources)
{
    if (!registry) {
        return PF_EMU_INVALID;
    }
    memset(registry, 0, sizeof *registry);
    if (host_abi == PF_EMU_ABI_UNKNOWN || (unsigned)host_abi >= PF_EMU_ABI_COUNT ||
        (available_resources & ~(unsigned)PF_RUNTIME_RES_ALL)) {
        return PF_EMU_INVALID;
    }
    registry->host_abi = host_abi;
    registry->available_resources = available_resources;
    return PF_EMU_OK;
}

static int usable(const pf_emu_registry *registry)
{
    return registry->host_abi != PF_EMU_ABI_UNKNOWN &&
           (unsigned)registry->host_abi < PF_EMU_ABI_COUNT &&
           registry->count <= PF_EMU_MAX_EMULATORS;
}

/* Every field except duplicate ID and capacity, which depend on the registry contents. */
static pf_emu_status check_descriptor(const pf_emu_descriptor *d)
{
    if (!valid_id(d->id) || (unsigned)d->abi >= PF_EMU_ABI_COUNT ||
        (unsigned)d->source >= PF_EMU_SOURCE_COUNT ||
        !valid_resources(d->resources) || d->priority > PF_EMU_MAX_PRIORITY ||
        d->extension_count > PF_EMU_MAX_EXTENSIONS || (d->extension_count && !d->extensions) ||
        !d->map) {
        return PF_EMU_INVALID;
    }
    for (size_t i = 0; i < d->extension_count; i++) {
        if (!valid_extension(d->extensions[i])) {
            return PF_EMU_INVALID;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(d->extensions[i], d->extensions[j]) == 0) {
                return PF_EMU_INVALID;
            }
        }
    }
    const pf_emulator_entry *entry;
    pf_emulator_status status = pf_emulator_lookup(d->map, d->system, &entry);
    if (status == PF_EMULATOR_NO_ADAPTER) {
        return PF_EMU_NO_ADAPTER;
    }
    return status == PF_EMULATOR_OK ? PF_EMU_OK : PF_EMU_INVALID;
}

static void store(pf_emu_registry *registry, const pf_emu_descriptor *d)
{
    pf_emu_record *record = &registry->records[registry->count++];
    memset(record, 0, sizeof *record);
    memcpy(record->id, d->id, strlen(d->id));
    record->entry = &d->map->entries[d->system];
    record->system = d->system;
    record->abi = d->abi;
    record->source = d->source;
    record->stock_load_verified = d->stock_load_verified != 0;
    record->resources = d->resources;
    record->priority = d->priority;
    for (size_t i = 0; i < d->extension_count; i++) {
        memcpy(record->extensions[i], d->extensions[i], strlen(d->extensions[i]));
    }
    record->extension_count = d->extension_count;
    record->state = PF_EMU_STATE_UNPROBED;
}

pf_emu_status pf_emu_registry_add(pf_emu_registry *registry, const pf_emu_descriptor *d)
{
    if (!registry || !d) {
        return PF_EMU_INVALID;
    }
    if (registry->discovering) {
        return PF_EMU_REENTRANT;
    }
    if (!usable(registry)) {
        return PF_EMU_INVALID;
    }
    pf_emu_status status = check_descriptor(d);
    if (status != PF_EMU_OK) {
        return status;
    }
    if (find_id(registry, d->id)) {
        return PF_EMU_DUPLICATE;
    }
    if (registry->count == PF_EMU_MAX_EMULATORS) {
        return PF_EMU_FULL;
    }
    store(registry, d);
    return PF_EMU_OK;
}

pf_emu_status pf_emu_registry_add_pfem(pf_emu_registry *registry, const pf_emulator_map *map,
                                       pf_emu_abi abi, unsigned resources)
{
    if (!registry || !map) {
        return PF_EMU_INVALID;
    }
    if (registry->discovering) {
        return PF_EMU_REENTRANT;
    }
    if (!usable(registry) || (unsigned)abi >= PF_EMU_ABI_COUNT || !valid_resources(resources)) {
        return PF_EMU_INVALID;
    }
    size_t rows = 0;
    for (uint32_t system = 0; system < PF_CATALOG_SYSTEM_COUNT; system++) {
        if (!map->entries[system].count) {
            continue;
        }
        if (find_id(registry, pf_catalog_system_key(system))) {
            return PF_EMU_DUPLICATE;
        }
        rows++;
    }
    if (rows > PF_EMU_MAX_EMULATORS - registry->count) {
        return PF_EMU_FULL;
    }
    for (uint32_t system = 0; system < PF_CATALOG_SYSTEM_COUNT; system++) {
        if (!map->entries[system].count) {
            continue;
        }
        pf_emu_descriptor d = {0};
        d.id = pf_catalog_system_key(system);
        d.map = map;
        d.system = system;
        d.abi = abi;
        d.source = PF_EMU_SOURCE_CONFIGURED;
        d.resources = resources;
        d.priority = PF_EMU_DEFAULT_PRIORITY;
        store(registry, &d);
    }
    return PF_EMU_OK;
}

static pf_emu_state probe_state(const pf_emu_probe *probe, pf_emu_role role, const char *root,
                                pf_emulator_span relative)
{
    pf_emu_probe_result result = probe->file(probe->context, role, root, relative);
    int executable = role == PF_EMU_ROLE_EXECUTABLE;
    switch (result) {
    case PF_EMU_PROBE_REGULAR:
        return PF_EMU_STATE_AVAILABLE;
    case PF_EMU_PROBE_MISSING:
        return executable ? PF_EMU_STATE_MISSING_EXECUTABLE : PF_EMU_STATE_MISSING_CORE;
    case PF_EMU_PROBE_NOT_REGULAR:
        return executable ? PF_EMU_STATE_EXECUTABLE_NOT_REGULAR : PF_EMU_STATE_CORE_NOT_REGULAR;
    case PF_EMU_PROBE_NOT_EXECUTABLE:
        return executable ? PF_EMU_STATE_EXECUTABLE_NOT_PERMITTED : PF_EMU_STATE_PROBE_ERROR;
    default:
        return PF_EMU_STATE_PROBE_ERROR;
    }
}

static pf_emu_state record_state(const pf_emu_registry *registry, const pf_emu_record *record,
                                 const pf_emu_probe *probe)
{
    if (record->abi == PF_EMU_ABI_UNKNOWN) {
        return PF_EMU_STATE_ABI_UNKNOWN;
    }
    if (record->abi != registry->host_abi) {
        return PF_EMU_STATE_ABI_MISMATCH;
    }
    if (record->source == PF_EMU_SOURCE_STOCK && !record->stock_load_verified) {
        return PF_EMU_STATE_UNVERIFIED_STOCK;
    }
    if (record->resources & ~registry->available_resources) {
        return PF_EMU_STATE_RESOURCES_UNAVAILABLE;
    }
    const char *root = registry->emulator_root;
    pf_emu_state state = probe_state(probe, PF_EMU_ROLE_EXECUTABLE, root,
                                     record->entry->executable);
    if (state != PF_EMU_STATE_AVAILABLE || !record->entry->core.length) {
        return state;
    }
    return probe_state(probe, PF_EMU_ROLE_CORE, root, record->entry->core);
}

pf_emu_status pf_emu_registry_add_meta(pf_emu_registry *registry, const pf_emulator_map *map,
                                       const pf_emu_meta *meta)
{
    if (!registry || !map || !meta) return PF_EMU_INVALID;
    if (registry->discovering) return PF_EMU_REENTRANT;
    if (!usable(registry) || meta->count > PF_EMU_META_MAX_ROWS) return PF_EMU_INVALID;
    size_t map_count = 0;
    for (uint32_t s = 0; s < PF_CATALOG_SYSTEM_COUNT; s++)
        if (map->entries[s].count) map_count++;
    for (size_t i = 0; i < meta->count; i++)
        if (meta->rows[i].system >= PF_CATALOG_SYSTEM_COUNT ||
            !map->entries[meta->rows[i].system].count) return PF_EMU_NO_ADAPTER;
    if (meta->count != map_count) return PF_EMU_MISSING_METADATA;
    if (meta->count > PF_EMU_MAX_EMULATORS - registry->count) return PF_EMU_FULL;
    for (size_t i = 0; i < meta->count; i++) {
        const pf_emu_meta_row *r = &meta->rows[i];
        for (size_t j = 0; j < i; j++)
            if (r->system == meta->rows[j].system || strcmp(r->id, meta->rows[j].id) == 0)
                return PF_EMU_DUPLICATE;
        if (find_id(registry, r->id)) return PF_EMU_DUPLICATE;
        if (r->stock_load_verified != 0 && r->stock_load_verified != 1)
            return PF_EMU_INVALID;
        if (r->source != PF_EMU_SOURCE_STOCK && r->stock_load_verified)
            return PF_EMU_INVALID;
        pf_emu_descriptor d = {0};
        d.id = r->id; d.map = map; d.system = r->system; d.abi = r->abi;
        d.source = r->source; d.stock_load_verified = r->stock_load_verified;
        d.resources = r->resources; d.priority = r->priority;
        const char *extensions[PF_EMU_MAX_EXTENSIONS];
        for (size_t j = 0; j < r->extension_count; j++) extensions[j] = r->extensions[j];
        d.extensions = extensions; d.extension_count = r->extension_count;
        pf_emu_status status = check_descriptor(&d);
        if (status != PF_EMU_OK) return status;
    }
    for (uint32_t s = 0; s < PF_CATALOG_SYSTEM_COUNT; s++)
        for (size_t i = 0; i < meta->count; i++) {
            const pf_emu_meta_row *r = &meta->rows[i];
            if (r->system != s) continue;
            pf_emu_descriptor d = {0};
            d.id = r->id; d.map = map; d.system = s; d.abi = r->abi;
            d.source = r->source; d.stock_load_verified = r->stock_load_verified;
            d.resources = r->resources; d.priority = r->priority;
            const char *extensions[PF_EMU_MAX_EXTENSIONS];
            for (size_t j = 0; j < r->extension_count; j++) extensions[j] = r->extensions[j];
            d.extensions = extensions; d.extension_count = r->extension_count;
            store(registry, &d);
        }
    return PF_EMU_OK;
}

pf_emu_status pf_emu_registry_discover(pf_emu_registry *registry,
                                       pf_emulator_span emulator_root,
                                       const pf_emu_probe *probe)
{
    if (!registry) {
        return PF_EMU_INVALID;
    }
    if (registry->discovering) {
        return PF_EMU_REENTRANT;
    }
    if (!usable(registry) || !valid_root(emulator_root) || !probe || !probe->file) {
        return PF_EMU_INVALID;
    }
    memmove(registry->emulator_root, emulator_root.data, emulator_root.length);
    registry->emulator_root[emulator_root.length] = '\0';
    registry->discovering = 1;
    for (size_t i = 0; i < registry->count; i++) {
        registry->records[i].state = PF_EMU_STATE_UNPROBED;
    }
    for (size_t i = 0; i < registry->count; i++) {
        registry->records[i].state = record_state(registry, &registry->records[i], probe);
    }
    registry->discovering = 0;
    return PF_EMU_OK;
}

/* The ROM extension: bytes after the last dot of the final path component, unless that dot
 * starts the component or ends the path. Otherwise the ROM has no extension. */
static pf_emulator_span rom_extension(pf_emulator_span relative)
{
    if (!relative.data || !relative.length) {
        return (pf_emulator_span){NULL, 0};
    }
    size_t start = 0;
    size_t dot = 0;
    int found = 0;
    for (size_t i = 0; i < relative.length; i++) {
        if (relative.data[i] == '/') {
            start = i + 1;
            found = 0;
        } else if (relative.data[i] == '.') {
            dot = i;
            found = 1;
        }
    }
    if (!found || dot == start || dot + 1 == relative.length) {
        return (pf_emulator_span){relative.data + relative.length, 0};
    }
    return (pf_emulator_span){relative.data + dot + 1, relative.length - dot - 1};
}

static int extension_equals(pf_emulator_span extension, const char *declared)
{
    size_t length = strlen(declared);
    if (extension.length != length) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        char c = extension.data[i];
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if (c != declared[i]) {
            return 0;
        }
    }
    return 1;
}

int pf_emu_accepts(const pf_emu_record *record, pf_emulator_span relative)
{
    if (!record || (!relative.data && relative.length)) {
        return 0;
    }
    if (!record->extension_count) {
        return 1;
    }
    pf_emulator_span extension = rom_extension(relative);
    for (size_t i = 0; i < record->extension_count && i < PF_EMU_MAX_EXTENSIONS; i++) {
        if (extension_equals(extension, record->extensions[i])) {
            return 1;
        }
    }
    return 0;
}

/* Strict order: lower priority, then bytewise-smaller ID (IDs are unique). */
static int preferred(const pf_emu_record *a, const pf_emu_record *b)
{
    if (!b) {
        return 1;
    }
    if (a->priority != b->priority) {
        return a->priority < b->priority;
    }
    return strcmp(a->id, b->id) < 0;
}

static pf_emu_status select_explicit(const pf_emu_registry *registry, uint32_t system,
                                     pf_emulator_span relative, const char *emulator_id,
                                     pf_emu_selection *selection)
{
    const pf_emu_record *record = find_id(registry, emulator_id);
    if (!record) {
        return PF_EMU_NOT_FOUND;
    }
    if (record->system != system) {
        return PF_EMU_WRONG_SYSTEM;
    }
    if (!pf_emu_accepts(record, relative)) {
        return PF_EMU_UNSUPPORTED_FORMAT;
    }
    if (record->state != PF_EMU_STATE_AVAILABLE) {
        selection->blocker = record;
        return PF_EMU_UNAVAILABLE;
    }
    selection->record = record;
    return PF_EMU_OK;
}

pf_emu_status pf_emu_select(const pf_emu_registry *registry, uint32_t system,
                            pf_emulator_span relative, const char *emulator_id,
                            pf_emu_selection *selection)
{
    if (!selection) {
        return PF_EMU_INVALID;
    }
    memset(selection, 0, sizeof *selection);
    pf_emu_status status = PF_EMU_INVALID;
    if (registry && registry->discovering) {
        status = PF_EMU_REENTRANT;
    } else if (registry && usable(registry) && system < PF_CATALOG_SYSTEM_COUNT &&
               pf_storage_valid_relative(relative.data, relative.length) &&
               (!emulator_id || valid_id(emulator_id))) {
        for (size_t i = 0; i < registry->count; i++) {
            const pf_emu_record *record = &registry->records[i];
            if (record->system != system) {
                continue;
            }
            selection->candidates++;
            if (!pf_emu_accepts(record, relative)) {
                continue;
            }
            selection->format_matches++;
            if (record->state == PF_EMU_STATE_AVAILABLE) {
                if (preferred(record, selection->record)) {
                    selection->record = record;
                }
            } else if (preferred(record, selection->blocker)) {
                selection->blocker = record;
            }
        }
        if (emulator_id) {
            selection->record = NULL;
            selection->blocker = NULL;
            status = select_explicit(registry, system, relative, emulator_id, selection);
        } else if (selection->record) {
            selection->blocker = NULL;
            status = PF_EMU_OK;
        } else if (!selection->candidates) {
            status = PF_EMU_NO_EMULATOR;
        } else if (!selection->format_matches) {
            status = PF_EMU_UNSUPPORTED_FORMAT;
        } else {
            status = PF_EMU_NONE_AVAILABLE;
        }
    }
    selection->status = status;
    if (status != PF_EMU_OK) {
        selection->record = NULL;
    }
    if (status != PF_EMU_UNAVAILABLE && status != PF_EMU_NONE_AVAILABLE) {
        selection->blocker = NULL;
    }
    return status;
}

const char *pf_emu_status_name(pf_emu_status status)
{
    static const char *const names[PF_EMU_STATUS_COUNT] = {
        "OK", "INVALID", "DUPLICATE", "FULL", "NO_ADAPTER", "NOT_FOUND", "WRONG_SYSTEM",
        "UNAVAILABLE", "UNSUPPORTED_FORMAT", "NONE_AVAILABLE", "NO_EMULATOR", "REENTRANT",
        "MISSING_METADATA"
    };
    return (unsigned)status < PF_EMU_STATUS_COUNT ? names[status] : "INVALID";
}

const char *pf_emu_state_name(pf_emu_state state)
{
    static const char *const names[PF_EMU_STATE_COUNT] = {
        "AVAILABLE", "UNPROBED", "ABI_UNKNOWN", "ABI_MISMATCH", "UNVERIFIED_STOCK",
        "RESOURCES_UNAVAILABLE", "MISSING_EXECUTABLE", "EXECUTABLE_NOT_REGULAR",
        "EXECUTABLE_NOT_PERMITTED", "MISSING_CORE", "CORE_NOT_REGULAR", "PROBE_ERROR"
    };
    return (unsigned)state < PF_EMU_STATE_COUNT ? names[state] : "INVALID";
}
