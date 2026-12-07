#define _FILE_OFFSET_BITS 64
#define _POSIX_C_SOURCE 200809L
#include "pf_gaming_state.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define GS_PATH_MAX 4096u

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
    if (!id || strncmp(id, "game:v1:", 8) != 0) {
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

static pf_gs_status parse_file(const unsigned char *bytes, size_t length,
                               pf_gaming_state *out)
{
    char buffer[PF_GS_MAX_FILE_SIZE + 1u];
    char *lines[PF_GS_MAX_FAVORITES + PF_GS_MAX_HISTORY + 5u];
    size_t line_count = 0;
    size_t start = 0;
    size_t crc_line;
    uint32_t schema;
    uint32_t generation;
    uint32_t next_seq;
    uint32_t expected_crc = 0;
    uint32_t actual_crc;
    pf_gaming_state parsed;
    if (!bytes || !out || !length || length > PF_GS_MAX_FILE_SIZE ||
        bytes[length - 1u] != '\n' || memchr(bytes, '\0', length) ||
        memchr(bytes, '\r', length)) {
        return PF_GS_CORRUPT;
    }
    memcpy(buffer, bytes, length);
    buffer[length] = '\0';
    for (size_t i = 0; i < length; i++) {
        if (buffer[i] == '\n') {
            buffer[i] = '\0';
            if (line_count >= sizeof lines / sizeof lines[0]) {
                return PF_GS_CORRUPT;
            }
            lines[line_count++] = buffer + start;
            start = i + 1u;
        }
    }
    if (start != length || line_count == 0 ||
        strncmp(lines[0], "PFGS ", 5) != 0) {
        return PF_GS_CORRUPT;
    }
    if (!parse_u32(lines[0] + 5, &schema)) {
        return PF_GS_CORRUPT;
    }
    if (schema > PF_GS_SCHEMA_VERSION) {
        return PF_GS_UNSUPPORTED;
    }
    if (line_count < 4u) {
        return PF_GS_CORRUPT;
    }
    if (schema != PF_GS_SCHEMA_VERSION ||
        strncmp(lines[1], "generation ", 11) != 0 ||
        !parse_u32(lines[1] + 11, &generation) || generation == 0 ||
        strncmp(lines[2], "next_seq ", 9) != 0 ||
        !parse_u32(lines[2] + 9, &next_seq)) {
        return PF_GS_CORRUPT;
    }
    crc_line = line_count - 1u;
    if (strncmp(lines[crc_line], "crc32 ", 6) != 0 ||
        strlen(lines[crc_line]) != 14u) {
        return PF_GS_CORRUPT;
    }
    for (size_t i = 6; i < 14; i++) {
        unsigned char c = (unsigned char)lines[crc_line][i];
        unsigned digit;
        if (c >= '0' && c <= '9') {
            digit = (unsigned)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = (unsigned)(c - 'a' + 10);
        } else {
            return PF_GS_CORRUPT;
        }
        expected_crc = (expected_crc << 4) | digit;
    }
    actual_crc = crc32_bytes(bytes, (size_t)(lines[crc_line] - buffer));
    if (actual_crc != expected_crc) {
        return PF_GS_CORRUPT;
    }
    pf_gs_init(&parsed);
    parsed.generation = generation;
    parsed.next_seq = next_seq;
    int histories_started = 0;
    for (size_t i = 3; i < crc_line; i++) {
        char *line = lines[i];
        if (line[0] == 'F' && line[1] == ' ') {
            if (histories_started || parsed.favorite_count == PF_GS_MAX_FAVORITES ||
                !valid_id(line + 2)) {
                return PF_GS_CORRUPT;
            }
            pf_gs_favorite *entry = &parsed.favorites[parsed.favorite_count++];
            strcpy(entry->game_id, line + 2);
            if (parsed.favorite_count > 1u &&
                strcmp(parsed.favorites[parsed.favorite_count - 2u].game_id,
                       entry->game_id) >= 0) {
                return PF_GS_CORRUPT;
            }
        } else if (line[0] == 'H' && line[1] == ' ') {
            char *first = line + 2;
            char *space1 = strchr(first, ' ');
            char *space2;
            uint32_t count;
            uint32_t seq;
            histories_started = 1;
            if (!space1) {
                return PF_GS_CORRUPT;
            }
            *space1++ = '\0';
            space2 = strchr(space1, ' ');
            if (!space2 || parsed.history_count == PF_GS_MAX_HISTORY) {
                return PF_GS_CORRUPT;
            }
            *space2++ = '\0';
            if (!parse_u32(first, &count) || !count ||
                !parse_u32(space1, &seq) || seq >= next_seq ||
                !valid_id(space2)) {
                return PF_GS_CORRUPT;
            }
            pf_gs_history_entry *entry = &parsed.history[parsed.history_count++];
            entry->play_count = count;
            entry->last_seq = seq;
            strcpy(entry->game_id, space2);
            for (size_t j = 0; j + 1u < parsed.history_count; j++) {
                if (parsed.history[j].last_seq <= seq ||
                    !strcmp(parsed.history[j].game_id, entry->game_id)) {
                    return PF_GS_CORRUPT;
                }
            }
        } else {
            return PF_GS_CORRUPT;
        }
    }
    *out = parsed;
    return PF_GS_OK;
}

static pf_gs_status read_slot(const char *root, const char *name,
                              pf_gaming_state *state, int *exists)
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
        return errno == EACCES || errno == EPERM || errno == EROFS ?
            PF_GS_READ_ONLY : PF_GS_IO;
    }
    *exists = 1;
    if (!S_ISREG(info.st_mode) || info.st_size < 0 ||
        (uint64_t)info.st_size > PF_GS_MAX_FILE_SIZE) {
        return PF_GS_CORRUPT;
    }
    bytes = malloc(PF_GS_MAX_FILE_SIZE + 1u);
    if (!bytes) {
        return PF_GS_IO;
    }
    fd = open(path, O_RDONLY);
    if (fd < 0) {
        free(bytes);
        return errno == EACCES || errno == EPERM || errno == EROFS ?
            PF_GS_READ_ONLY : PF_GS_IO;
    }
    while (used <= PF_GS_MAX_FILE_SIZE) {
        ssize_t got = read(fd, bytes + used, PF_GS_MAX_FILE_SIZE + 1u - used);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got < 0) {
            close(fd);
            free(bytes);
            return PF_GS_IO;
        }
        if (!got) {
            break;
        }
        used += (size_t)got;
    }
    close(fd);
    pf_gs_status result = parse_file(bytes, used, state);
    free(bytes);
    return result;
}

pf_gs_status pf_gs_load(pf_gaming_state *state, const char *root)
{
    pf_gaming_state a;
    pf_gaming_state b;
    int has_a = 0;
    int has_b = 0;
    pf_gs_status sa;
    pf_gs_status sb;
    if (!state || !root || !*root) {
        return PF_GS_INVALID;
    }
    sa = read_slot(root, "gaming-state.a", &a, &has_a);
    sb = read_slot(root, "gaming-state.b", &b, &has_b);
    if (sa == PF_GS_UNSUPPORTED || sb == PF_GS_UNSUPPORTED) {
        return PF_GS_UNSUPPORTED;
    }
    int valid_a = sa == PF_GS_OK;
    int valid_b = sb == PF_GS_OK;
    if (valid_a && valid_b) {
        *state = a.generation > b.generation ? a : b;
        return PF_GS_OK;
    }
    if (valid_a || valid_b) {
        *state = valid_a ? a : b;
        return sa == PF_GS_CORRUPT || sb == PF_GS_CORRUPT ?
            PF_GS_FALLBACK : PF_GS_OK;
    }
    if (sa == PF_GS_READ_ONLY || sb == PF_GS_READ_ONLY) {
        return PF_GS_READ_ONLY;
    }
    if (sa == PF_GS_IO || sb == PF_GS_IO) {
        return PF_GS_IO;
    }
    if (!has_a && !has_b) {
        pf_gs_init(state);
        return PF_GS_EMPTY;
    }
    return PF_GS_CORRUPT;
}

int pf_gs_is_favorite(const pf_gaming_state *state, const char *game_id)
{
    if (!state || !valid_id(game_id)) {
        return 0;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!strcmp(state->favorites[i].game_id, game_id)) {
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
        state->favorite_count > PF_GS_MAX_FAVORITES) {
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
        outcome > PF_GS_CANCELLED || state->history_count > PF_GS_MAX_HISTORY) {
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
    if (entry->play_count != UINT32_MAX && !strcmp(entry->game_id, game_id)) {
        entry->play_count++;
    } else {
        memset(entry, 0, sizeof *entry);
        entry->play_count = 1u;
        strcpy(entry->game_id, game_id);
    }
    entry->last_seq = state->next_seq++;
    for (size_t i = index; i > 0 &&
         state->history[i - 1u].last_seq < entry->last_seq; i--) {
        pf_gs_history_entry swap = state->history[i - 1u];
        state->history[i - 1u] = state->history[i];
        state->history[i] = swap;
    }
    return PF_GS_OK;
}

const pf_gs_favorite *pf_gs_favorite_at(const pf_gaming_state *state,
                                         size_t index)
{
    return state && index < state->favorite_count ? &state->favorites[index] : NULL;
}

const pf_gs_history_entry *pf_gs_history_at(const pf_gaming_state *state,
                                             size_t index)
{
    return state && index < state->history_count ? &state->history[index] : NULL;
}

pf_gs_status pf_gs_count_unmatched(const pf_gaming_state *state,
                                   pf_gs_catalog_contains_fn contains,
                                   void *context, pf_gs_unmatched *out)
{
    pf_gs_unmatched result = {0, 0};
    if (!state || !contains || !out) {
        return PF_GS_INVALID;
    }
    for (size_t i = 0; i < state->favorite_count; i++) {
        if (!contains(state->favorites[i].game_id, context)) {
            result.favorites_unmatched++;
        }
    }
    for (size_t i = 0; i < state->history_count; i++) {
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
    pf_gaming_state current;
    pf_gs_status loaded;
    uint32_t generation;
    char *bytes;
    char slot[24];
    size_t used = 0;
    uint32_t crc;
    char relative[32];
    if (!state || !root || !*root || state->favorite_count > PF_GS_MAX_FAVORITES ||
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
        if (!valid_id(entry->game_id) || !entry->play_count ||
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
    loaded = pf_gs_load(&current, root);
    if (loaded == PF_GS_UNSUPPORTED || loaded == PF_GS_CORRUPT ||
        loaded == PF_GS_IO || loaded == PF_GS_READ_ONLY) {
        return loaded;
    }
    if (loaded == PF_GS_EMPTY) {
        generation = 1u;
        strcpy(slot, "gaming-state.a");
    } else {
        if (current.generation == UINT32_MAX) {
            return PF_GS_OVERFLOW;
        }
        generation = current.generation + 1u;
        strcpy(slot, current.generation % 2u ? "gaming-state.b" : "gaming-state.a");
    }
    bytes = malloc(PF_GS_MAX_FILE_SIZE);
    if (!bytes) {
        return PF_GS_IO;
    }
    int n = snprintf(bytes, PF_GS_MAX_FILE_SIZE, "PFGS 1\ngeneration %u\nnext_seq %u\n",
                     generation, state->next_seq);
    if (n < 0) {
        free(bytes);
        return PF_GS_IO;
    }
    used = (size_t)n;
    for (size_t i = 0; i < state->favorite_count; i++) {
        char line[PF_GS_MAX_GAME_ID + 4u];
        n = snprintf(line, sizeof line, "F %s\n", state->favorites[i].game_id);
        if (n < 0 || !append_text(bytes, PF_GS_MAX_FILE_SIZE, &used, line)) {
            free(bytes);
            return PF_GS_INVALID;
        }
    }
    for (size_t i = 0; i < state->history_count; i++) {
        char line[PF_GS_MAX_GAME_ID + 32u];
        n = snprintf(line, sizeof line, "H %u %u %s\n",
                     state->history[i].play_count, state->history[i].last_seq,
                     state->history[i].game_id);
        if (n < 0 || !append_text(bytes, PF_GS_MAX_FILE_SIZE, &used, line)) {
            free(bytes);
            return PF_GS_INVALID;
        }
    }
    crc = crc32_bytes((const unsigned char *)bytes, used);
    n = snprintf(bytes + used, PF_GS_MAX_FILE_SIZE - used, "crc32 %08x\n", crc);
    if (n < 0 || (size_t)n >= PF_GS_MAX_FILE_SIZE - used) {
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
