#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L
#include "pf_gaming_state.h"
#include "gaming_state_hooks.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define GS_PATH_MAX 4096u
/* Room for a maximum-size file plus the snprintf terminator. */
#define GS_SAVE_CAPACITY (PF_GS_MAX_FILE_SIZE + 1u)

static uint32_t crc32_bytes(const unsigned char *data, size_t length)
{
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; bit++) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xedb88320u & mask);
        }
    }
    return crc ^ 0xffffffffu;
}

static int valid_id(const char *id)
{
    const char *root;
    const char *system;
    const char *path;
    char root_id[PF_STORAGE_MAX_ROOT_ID + 1u];
    char derived[PF_GS_MAX_GAME_ID + 1u];
    char *end;
    unsigned long number;
    size_t root_length;
    size_t path_length;
    /* Caller-owned arrays may lack a terminator: bound the scan before any string call. */
    if (!id || !memchr(id, '\0', PF_GS_MAX_GAME_ID + 1u)) {
        return 0;
    }
    /* Q07 IDs may contain CR/LF, but one store line cannot carry them. */
    if (strncmp(id, "game:v1:", 8) != 0 || strpbrk(id, "\r\n")) {
        return 0;
    }
    root = id + 8;
    system = strchr(root, ':');
    if (!system || system == root) {
        return 0;
    }
    root_length = (size_t)(system - root);
    if (root_length > PF_STORAGE_MAX_ROOT_ID) {
        return 0;
    }
    memcpy(root_id, root, root_length);
    root_id[root_length] = '\0';
    system++;
    path = strchr(system, ':');
    if (!path || path == system || (system[0] == '0' && path > system + 1)) {
        return 0;
    }
    errno = 0;
    number = strtoul(system, &end, 10);
    if (errno || end != path || number >= PF_STORAGE_SYSTEM_COUNT) {
        return 0;
    }
    path++;
    path_length = strlen(path);
    if (path_length > PF_STORAGE_MAX_RELATIVE) {
        return 0;
    }
    if (pf_storage_game_id(root_id, (uint32_t)number, path, path_length,
                           derived, sizeof derived) != PF_STORAGE_OK) {
        return 0;
    }
    return strcmp(id, derived) == 0;
}

static int compare_favorite(const void *left, const void *right)
{
    const pf_gs_favorite *a = left;
    const pf_gs_favorite *b = right;
    return strcmp(a->game_id, b->game_id);
}

void pf_gs_init(pf_gaming_state *state)
{
    if (state) {
        memset(state, 0, sizeof *state);
        state->next_seq = 1u;
    }
}

void pf_gs_free(pf_gaming_state *state)
{
    pf_gs_init(state);
}

const char *pf_gs_status_name(pf_gs_status status)
{
    static const char *names[] = {
        "OK", "EMPTY", "FALLBACK", "CORRUPT", "UNSUPPORTED",
        "IO", "READ_ONLY", "INVALID", "OVERFLOW"
    };
    if (status < PF_GS_OK || status > PF_GS_OVERFLOW) {
        return "INVALID";
    }
    return names[status];
}

static int parse_u32(const char *text, uint32_t *value)
{
    uint64_t number = 0;
    if (!text || !*text || (text[0] == '0' && text[1] != '\0')) {
        return 0;
    }
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p < '0' || *p > '9') {
            return 0;
        }
        number = number * 10u + (uint64_t)(*p - '0');
        if (number > UINT32_MAX) {
            return 0;
        }
    }
    *value = (uint32_t)number;
    return 1;
}

/* The header decides the schema before any v1 rule: future files may differ entirely. */
/* Any canonical decimal above 1, at any width, is a future schema and is never replaced. */
static pf_gs_status header_status(const unsigned char *bytes, size_t length)
{
    const unsigned char *end = memchr(bytes, '\n', length);
    /* A read capped at the bound may end inside a long header: judge the digits seen. */
    size_t header_length = end ? (size_t)(end - bytes) :
        length > PF_GS_MAX_FILE_SIZE ? length : 0u;
    if (header_length < 6u || memcmp(bytes, "PFGS ", 5) != 0 || bytes[5] == '0') {
        return PF_GS_CORRUPT;
    }
    for (size_t i = 5u; i < header_length; i++) {
        if (bytes[i] < '0' || bytes[i] > '9') {
            return PF_GS_CORRUPT;
        }
    }
    return header_length == 6u && bytes[5] == '1' ? PF_GS_OK : PF_GS_UNSUPPORTED;
}

static pf_gs_status parse_file(unsigned char *bytes, size_t length,
                               pf_gaming_state *out, uint32_t *generation_out)
{
    const size_t max_lines = PF_GS_MAX_FAVORITES + PF_GS_MAX_HISTORY + 5u;
    char **lines = NULL;
    char *last_favorite = NULL;
    /* At most 100 pointers into the heap-owned serialized bytes. */
    char *history_ids[PF_GS_MAX_HISTORY];
    pf_gaming_state *parsed = NULL;
    size_t line_count = 0;
    size_t start = 0;
    size_t trailer_start;
    size_t crc_line;
    uint32_t schema;
    uint32_t generation;
    uint32_t next_seq;
    uint32_t previous_seq = UINT32_MAX;
    uint32_t expected_crc = 0;
    uint32_t actual_crc;
    size_t favorite_count = 0;
    size_t history_count = 0;
    int histories_started = 0;
    pf_gs_status status = PF_GS_CORRUPT;
    if (!bytes || length < 2u) {
        return PF_GS_CORRUPT;
    }
    status = header_status(bytes, length);
    if (status != PF_GS_OK) {
        return status;
    }
    status = PF_GS_CORRUPT;
    if (length > PF_GS_MAX_FILE_SIZE ||
        bytes[length - 1u] != '\n' || memchr(bytes, '\0', length) ||
        memchr(bytes, '\r', length)) {
        return PF_GS_CORRUPT;
    }
    trailer_start = length - 2u;
    while (trailer_start > 0 && bytes[trailer_start] != '\n') {
        trailer_start--;
    }
    trailer_start++;
    actual_crc = crc32_bytes(bytes, trailer_start);
    lines = malloc(max_lines * sizeof *lines);
    if (!lines) {
        return PF_GS_IO;
    }
    for (size_t i = 0; i < length; i++) {
        if (bytes[i] == '\n') {
            bytes[i] = '\0';
            if (line_count == max_lines) {
                goto done;
            }
            lines[line_count++] = (char *)bytes + start;
            start = i + 1u;
        }
    }
    if (start != length || line_count == 0 ||
        strncmp(lines[0], "PFGS ", 5) != 0 ||
        !parse_u32(lines[0] + 5, &schema)) {
        goto done;
    }
    if (schema > PF_GS_SCHEMA_VERSION) {
        status = PF_GS_UNSUPPORTED;
        goto done;
    }
    if (line_count < 4u || schema != PF_GS_SCHEMA_VERSION ||
        strncmp(lines[1], "generation ", 11) != 0 ||
        !parse_u32(lines[1] + 11, &generation) || generation == 0 ||
        strncmp(lines[2], "next_seq ", 9) != 0 ||
        !parse_u32(lines[2] + 9, &next_seq) || next_seq == 0) {
        goto done;
    }
    crc_line = line_count - 1u;
    if (strncmp(lines[crc_line], "crc32 ", 6) != 0 ||
        strlen(lines[crc_line]) != 14u) {
        goto done;
    }
    for (size_t i = 6; i < 14; i++) {
        unsigned char c = (unsigned char)lines[crc_line][i];
        unsigned digit;
        if (c >= '0' && c <= '9') {
            digit = (unsigned)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = (unsigned)(c - 'a' + 10);
        } else {
            goto done;
        }
        expected_crc = (expected_crc << 4) | digit;
    }
    if (actual_crc != expected_crc) {
        goto done;
    }
    if (out) {
        parsed = malloc(sizeof *parsed);
        if (!parsed) {
            status = PF_GS_IO;
            goto done;
        }
        pf_gs_init(parsed);
        parsed->generation = generation;
        parsed->next_seq = next_seq;
    }
    for (size_t i = 3; i < crc_line; i++) {
        char *line = lines[i];
        if (line[0] == 'F' && line[1] == ' ') {
            char *id = line + 2;
            if (histories_started || favorite_count == PF_GS_MAX_FAVORITES ||
                !valid_id(id) || (last_favorite && strcmp(last_favorite, id) >= 0)) {
                goto done;
            }
            last_favorite = id;
            favorite_count++;
            if (parsed) {
                strcpy(parsed->favorites[parsed->favorite_count++].game_id, id);
            }
        } else if (line[0] == 'H' && line[1] == ' ') {
            char *first = line + 2;
            char *space1 = strchr(first, ' ');
            char *space2;
            uint32_t count;
            uint32_t seq;
            histories_started = 1;
            if (!space1 || history_count == PF_GS_MAX_HISTORY) {
                goto done;
            }
            *space1++ = '\0';
            space2 = strchr(space1, ' ');
            if (!space2) {
                goto done;
            }
            *space2++ = '\0';
            if (!parse_u32(first, &count) || !count ||
                !parse_u32(space1, &seq) || !seq || seq >= next_seq ||
                !valid_id(space2)) {
                goto done;
            }
            if (seq >= previous_seq) {
                goto done;
            }
            previous_seq = seq;
            for (size_t j = 0; j < history_count; j++) {
                if (!strcmp(history_ids[j], space2)) {
                    goto done;
                }
            }
            history_ids[history_count] = space2;
            if (parsed) {
                pf_gs_history_entry *entry = &parsed->history[history_count];
                entry->play_count = count;
                entry->last_seq = seq;
                strcpy(entry->game_id, space2);
                parsed->history_count++;
            }
            history_count++;
        } else {
            goto done;
        }
    }
    if (generation_out) {
        *generation_out = generation;
    }
    if (parsed) {
        *out = *parsed;
    }
    status = PF_GS_OK;

done:
    free(parsed);
    free(lines);
    return status;
}

/* STORAGE.md errno table, shared by every stat, open and read stage. */
static pf_gs_status errno_status(int error)
{
    return error == EACCES || error == EPERM || error == EROFS ? PF_GS_READ_ONLY : PF_GS_IO;
}

/* STORAGE.md section 5: a missing or non-directory root is unavailable storage. */
static pf_gs_status root_status(const char *root)
{
    struct stat info;
    if (stat(root, &info) != 0) {
        return errno_status(errno);
    }
    return S_ISDIR(info.st_mode) ? PF_GS_OK : PF_GS_IO;
}

/* Caller-owned states are checked before any mutation or write. */
static pf_gs_status validate_state(const pf_gaming_state *state)
{
    if (state->favorite_count > PF_GS_MAX_FAVORITES ||
        state->history_count > PF_GS_MAX_HISTORY || !state->next_seq) {
        return PF_GS_INVALID;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!valid_id(state->favorites[i].game_id) ||
            (i && strcmp(state->favorites[i - 1u].game_id,
                         state->favorites[i].game_id) >= 0)) {
            return PF_GS_INVALID;
        }
    }
    for (size_t i = 0; i < state->history_count; i++) {
        const pf_gs_history_entry *entry = &state->history[i];
        if (!valid_id(entry->game_id) || !entry->play_count || !entry->last_seq ||
            entry->last_seq >= state->next_seq ||
            (i && state->history[i - 1u].last_seq <= entry->last_seq)) {
            return PF_GS_INVALID;
        }
        for (size_t j = 0; j < i; j++) {
            if (!strcmp(state->history[j].game_id, entry->game_id)) {
                return PF_GS_INVALID;
            }
        }
    }
    return PF_GS_OK;
}

static pf_gs_read_fn slot_read = read;

void pf_gs_set_read_fn(pf_gs_read_fn fn)
{
    slot_read = fn ? fn : read;
}

static pf_gs_status read_slot(const char *root, const char *name,
                              pf_gaming_state *state, int *exists,
                              uint32_t *generation)
{
    char path[GS_PATH_MAX];
    struct stat info;
    int fd;
    unsigned char *bytes;
    size_t used = 0;
    int n;
    if (!root || !*root) {
        return PF_GS_INVALID;
    }
    n = snprintf(path, sizeof path, "%s/%s", root, name);
    if (n < 0 || (size_t)n >= sizeof path) {
        return PF_GS_INVALID;
    }
    if (lstat(path, &info) != 0) {
        if (errno == ENOENT) {
            *exists = 0;
            return PF_GS_EMPTY;
        }
        return errno_status(errno);
    }
    *exists = 1;
    if (!S_ISREG(info.st_mode)) {
        return PF_GS_CORRUPT;
    }
    bytes = malloc(PF_GS_MAX_FILE_SIZE + 1u);
    if (!bytes) {
        return PF_GS_IO;
    }
    fd = open(path, O_RDONLY);
    if (fd < 0) {
        free(bytes);
        return errno_status(errno);
    }
    while (used <= PF_GS_MAX_FILE_SIZE) {
        ssize_t got = slot_read(fd, bytes + used, PF_GS_MAX_FILE_SIZE + 1u - used);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got < 0) {
            /* Same errno table as open: a permission error while reading is READ_ONLY. */
            int error = errno;
            close(fd);
            free(bytes);
            return errno_status(error);
        }
        if (!got) {
            break;
        }
        used += (size_t)got;
    }
    close(fd);
    pf_gs_status result = parse_file(bytes, used, state, generation);
    free(bytes);
    return result;
}

pf_gs_status pf_gs_load(pf_gaming_state *state, const char *root)
{
    pf_gaming_state *a;
    pf_gaming_state *b;
    int has_a = 0;
    int has_b = 0;
    pf_gs_status sa;
    pf_gs_status sb;
    if (!state || !root || !*root) {
        return PF_GS_INVALID;
    }
    sa = root_status(root);
    if (sa != PF_GS_OK) {
        return sa;
    }
    a = malloc(sizeof *a);
    b = malloc(sizeof *b);
    if (!a || !b) {
        free(a);
        free(b);
        return PF_GS_IO;
    }
    sa = read_slot(root, "gaming-state.a", a, &has_a, NULL);
    sb = read_slot(root, "gaming-state.b", b, &has_b, NULL);
    if (sa == PF_GS_UNSUPPORTED || sb == PF_GS_UNSUPPORTED) {
        sa = PF_GS_UNSUPPORTED;
    } else if (sa == PF_GS_INVALID || sb == PF_GS_INVALID) {
        sa = PF_GS_INVALID;
    } else if (sa == PF_GS_OK && sb == PF_GS_OK) {
        *state = a->generation >= b->generation ? *a : *b;
        sa = PF_GS_OK;
    } else if (sa == PF_GS_OK || sb == PF_GS_OK) {
        if (sa != PF_GS_OK) {
            *state = *b;
        } else {
            *state = *a;
        }
        /* The unusable slot (corrupt, unreadable) may hold a newer generation. */
        sa = (sa != PF_GS_OK && sa != PF_GS_EMPTY) || (sb != PF_GS_OK && sb != PF_GS_EMPTY) ?
            PF_GS_FALLBACK : PF_GS_OK;
    } else if (sa == PF_GS_READ_ONLY || sb == PF_GS_READ_ONLY) {
        sa = PF_GS_READ_ONLY;
    } else if (sa == PF_GS_IO || sb == PF_GS_IO) {
        sa = PF_GS_IO;
    } else if (!has_a && !has_b) {
        pf_gs_init(state);
        sa = PF_GS_EMPTY;
    } else {
        sa = PF_GS_CORRUPT;
    }
    free(a);
    free(b);
    return sa;
}

int pf_gs_is_favorite(const pf_gaming_state *state, const char *game_id)
{
    /* Cheap bounds only: this runs per visible row. Compares stay inside each array. */
    if (!state || !valid_id(game_id) || state->favorite_count > PF_GS_MAX_FAVORITES) {
        return 0;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!strncmp(state->favorites[i].game_id, game_id, PF_GS_MAX_GAME_ID + 1u)) {
            return 1;
        }
    }
    return 0;
}

pf_gs_status pf_gs_set_favorite(pf_gaming_state *state, const char *game_id,
                                int enabled)
{
    size_t index;
    if (!state || !valid_id(game_id) || (enabled != 0 && enabled != 1) ||
        validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    for (index = 0; index < state->favorite_count; index++) {
        if (!strcmp(state->favorites[index].game_id, game_id)) {
            break;
        }
    }
    if (enabled && index == state->favorite_count) {
        if (state->favorite_count == PF_GS_MAX_FAVORITES) {
            return PF_GS_INVALID;
        }
        strcpy(state->favorites[state->favorite_count++].game_id, game_id);
        qsort(state->favorites, state->favorite_count, sizeof state->favorites[0],
              compare_favorite);
    } else if (!enabled && index < state->favorite_count) {
        for (size_t i = index + 1u; i < state->favorite_count; i++) {
            state->favorites[i - 1u] = state->favorites[i];
        }
        memset(&state->favorites[--state->favorite_count], 0,
               sizeof state->favorites[0]);
    }
    return PF_GS_OK;
}

pf_gs_status pf_gs_record_play(pf_gaming_state *state, const char *game_id,
                               pf_gs_outcome outcome)
{
    size_t index;
    if (!state || !valid_id(game_id) || outcome < PF_GS_SUCCESS ||
        outcome > PF_GS_CANCELLED || validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    if (outcome != PF_GS_SUCCESS) {
        return PF_GS_OK;
    }
    if (state->next_seq == UINT32_MAX) {
        return PF_GS_OVERFLOW;
    }
    for (index = 0; index < state->history_count; index++) {
        if (!strcmp(state->history[index].game_id, game_id)) {
            break;
        }
    }
    if (index == state->history_count && state->history_count == PF_GS_MAX_HISTORY) {
        index = state->history_count - 1u;
    } else if (index == state->history_count) {
        state->history_count++;
    }
    pf_gs_history_entry *entry = &state->history[index];
    if (!strcmp(entry->game_id, game_id)) {
        if (entry->play_count != UINT32_MAX) {
            entry->play_count++;
        }
    } else {
        memset(entry, 0, sizeof *entry);
        entry->play_count = 1u;
        strcpy(entry->game_id, game_id);
    }
    entry->last_seq = state->next_seq++;
    size_t position = index;
    uint32_t recorded_seq = entry->last_seq;
    while (position > 0 && state->history[position - 1u].last_seq < recorded_seq) {
        pf_gs_history_entry swap = state->history[position - 1u];
        state->history[position - 1u] = state->history[position];
        state->history[position] = swap;
        position--;
    }
    return PF_GS_OK;
}

const pf_gs_favorite *pf_gs_favorite_at(const pf_gaming_state *state,
                                         size_t index)
{
    /* A count above capacity reads as empty, like is_favorite. */
    return state && state->favorite_count <= PF_GS_MAX_FAVORITES &&
        index < state->favorite_count ? &state->favorites[index] : NULL;
}

const pf_gs_history_entry *pf_gs_history_at(const pf_gaming_state *state,
                                             size_t index)
{
    return state && state->history_count <= PF_GS_MAX_HISTORY &&
        index < state->history_count ? &state->history[index] : NULL;
}

pf_gs_status pf_gs_count_unmatched(const pf_gaming_state *state,
                                   pf_gs_catalog_contains_fn contains,
                                   void *context, pf_gs_unmatched *out)
{
    pf_gs_unmatched result = {0, 0};
    if (!state || !contains || !out || validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    /* The callback may alias the state: scan only the counts validated above. */
    const size_t favorite_count = state->favorite_count;
    const size_t history_count = state->history_count;
    for (size_t i = 0; i < favorite_count; i++) {
        if (!contains(state->favorites[i].game_id, context)) {
            result.favorites_unmatched++;
        }
    }
    for (size_t i = 0; i < history_count; i++) {
        if (!contains(state->history[i].game_id, context)) {
            result.history_unmatched++;
        }
    }
    *out = result;
    return PF_GS_OK;
}

static int append_text(char *buffer, size_t capacity, size_t *used,
                       const char *text)
{
    size_t length = strlen(text);
    if (length >= capacity - *used) {
        return 0;
    }
    memcpy(buffer + *used, text, length);
    *used += length;
    return 1;
}

pf_gs_status pf_gs_save(const pf_gaming_state *state, const char *root)
{
    int has_a = 0;
    int has_b = 0;
    int selected_slot;
    uint32_t generation_a = 0;
    uint32_t generation_b = 0;
    uint32_t generation;
    pf_gs_status status_a;
    pf_gs_status status_b;
    char *bytes;
    char slot[24];
    size_t used = 0;
    uint32_t crc;
    char relative[32];
    if (!state || !root || !*root || validate_state(state) != PF_GS_OK) {
        return PF_GS_INVALID;
    }
    status_a = root_status(root);
    if (status_a != PF_GS_OK) {
        return status_a;
    }
    status_a = read_slot(root, "gaming-state.a", NULL, &has_a, &generation_a);
    status_b = read_slot(root, "gaming-state.b", NULL, &has_b, &generation_b);
    if (status_a == PF_GS_UNSUPPORTED || status_b == PF_GS_UNSUPPORTED) {
        return PF_GS_UNSUPPORTED;
    }
    if (status_a == PF_GS_INVALID || status_b == PF_GS_INVALID) {
        return PF_GS_INVALID;
    }
    if (status_a == PF_GS_READ_ONLY || status_b == PF_GS_READ_ONLY) {
        return PF_GS_READ_ONLY;
    }
    if (status_a == PF_GS_IO || status_b == PF_GS_IO) {
        return PF_GS_IO;
    }
    if (status_a != PF_GS_OK && status_b != PF_GS_OK) {
        if (status_a == PF_GS_EMPTY && status_b == PF_GS_EMPTY) {
            generation = 1u;
            strcpy(slot, "gaming-state.a");
        } else {
            return PF_GS_CORRUPT;
        }
    } else if (status_a == PF_GS_OK && status_b == PF_GS_OK) {
        selected_slot = generation_a >= generation_b ? 0 : 1;
        generation = generation_a >= generation_b ? generation_a : generation_b;
        if (generation == UINT32_MAX) {
            return PF_GS_OVERFLOW;
        }
        generation++;
        strcpy(slot, selected_slot == 0 ? "gaming-state.b" : "gaming-state.a");
    } else if (status_a == PF_GS_OK) {
        selected_slot = 0;
        generation = generation_a;
        if (generation == UINT32_MAX) {
            return PF_GS_OVERFLOW;
        }
        generation++;
        strcpy(slot, "gaming-state.b");
    } else {
        selected_slot = 1;
        generation = generation_b;
        if (generation == UINT32_MAX) {
            return PF_GS_OVERFLOW;
        }
        generation++;
        strcpy(slot, "gaming-state.a");
    }
    bytes = malloc(GS_SAVE_CAPACITY);
    if (!bytes) {
        return PF_GS_IO;
    }
    int n = snprintf(bytes, GS_SAVE_CAPACITY, "PFGS 1\ngeneration %u\nnext_seq %u\n",
                     generation, state->next_seq);
    if (n < 0) {
        free(bytes);
        return PF_GS_IO;
    }
    used = (size_t)n;
    for (size_t i = 0; i < state->favorite_count; i++) {
        char line[PF_GS_MAX_GAME_ID + 4u];
        n = snprintf(line, sizeof line, "F %s\n", state->favorites[i].game_id);
        if (n < 0 || !append_text(bytes, GS_SAVE_CAPACITY, &used, line)) {
            free(bytes);
            return PF_GS_INVALID;
        }
    }
    for (size_t i = 0; i < state->history_count; i++) {
        char line[PF_GS_MAX_GAME_ID + 32u];
        n = snprintf(line, sizeof line, "H %u %u %s\n",
                     state->history[i].play_count, state->history[i].last_seq,
                     state->history[i].game_id);
        if (n < 0 || !append_text(bytes, GS_SAVE_CAPACITY, &used, line)) {
            free(bytes);
            return PF_GS_INVALID;
        }
    }
    crc = crc32_bytes((const unsigned char *)bytes, used);
    n = snprintf(bytes + used, GS_SAVE_CAPACITY - used, "crc32 %08x\n", crc);
    if (n < 0 || (size_t)n >= GS_SAVE_CAPACITY - used) {
        free(bytes);
        return PF_GS_INVALID;
    }
    used += (size_t)n;
    snprintf(relative, sizeof relative, "%s", slot);
    pf_storage_status stored = pf_storage_atomic_write(root, relative,
        strlen(relative), bytes, used, PF_STORAGE_FAULT_NONE);
    free(bytes);
    if (stored == PF_STORAGE_OK) {
        return PF_GS_OK;
    }
    if (stored == PF_STORAGE_READ_ONLY) {
        return PF_GS_READ_ONLY;
    }
    if (stored == PF_STORAGE_INVALID) {
        return PF_GS_INVALID;
    }
    return PF_GS_IO;
}
