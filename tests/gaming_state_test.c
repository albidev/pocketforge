#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_gaming_state.h"
#include "../sdk/src/storage_hooks.h"
#include "../sdk/src/gaming_state_hooks.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(value) do { checks++; if (!(value)) { \
    fprintf(stderr, "CHECK failed at %d: %s\n", __LINE__, #value); failures++; \
} } while (0)

static int failures;
static int checks;
static char root[512];
static char path[2048];
static char rom_path[4096];
static const char rom_bytes[] = "unchanged synthetic ROM";
static pf_gaming_state state;
static pf_gaming_state restored;
static const char *alpha = "game:v1:main:7:synthetic/alpha.nes";
static const char *beta = "game:v1:main:4:synthetic/beta.gba";
static int fail_write;
static int fail_rename;
static int fail_fsync_call;
static int fsync_calls;

static void clear_slots(void)
{
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    unlink(path);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    unlink(path);
}

static void assert_payload_equal(const pf_gaming_state *left,
                                 const pf_gaming_state *right)
{
    CHECK(left->generation == right->generation);
    CHECK(left->next_seq == right->next_seq);
    CHECK(left->favorite_count == right->favorite_count);
    CHECK(left->history_count == right->history_count);
    for (size_t i = 0; i < left->favorite_count; i++) {
        CHECK(strcmp(left->favorites[i].game_id, right->favorites[i].game_id) == 0);
    }
    for (size_t i = 0; i < left->history_count; i++) {
        CHECK(left->history[i].play_count == right->history[i].play_count);
        CHECK(left->history[i].last_seq == right->history[i].last_seq);
        CHECK(strcmp(left->history[i].game_id, right->history[i].game_id) == 0);
    }
}

static void assert_states_equal(const pf_gaming_state *left,
                                const pf_gaming_state *right)
{
    CHECK(left->revision == right->revision);
    assert_payload_equal(left, right);
}

static int copy_file(const char *source, const char *target)
{
    FILE *input = fopen(source, "rb");
    FILE *output;
    unsigned char buffer[4096];
    size_t count;
    if (!input) {
        return 0;
    }
    output = fopen(target, "wb");
    if (!output) {
        fclose(input);
        return 0;
    }
    while ((count = fread(buffer, 1, sizeof buffer, input)) > 0) {
        if (fwrite(buffer, 1, count, output) != count) {
            fclose(input);
            fclose(output);
            return 0;
        }
    }
    return fclose(input) == 0 && fclose(output) == 0;
}

static int read_file(const char *filename, unsigned char **bytes, size_t *length)
{
    struct stat info;
    FILE *file;
    if (stat(filename, &info) != 0 || info.st_size < 0) {
        return 0;
    }
    *length = (size_t)info.st_size;
    *bytes = malloc(*length ? *length : 1u);
    if (!*bytes) {
        return 0;
    }
    file = fopen(filename, "rb");
    if (!file) {
        free(*bytes);
        *bytes = NULL;
        return 0;
    }
    int ok = fread(*bytes, 1, *length, file) == *length;
    ok = fclose(file) == 0 && ok;
    return ok;
}

static int same_mtime(const struct stat *left, const struct stat *right)
{
    return left->st_mtime == right->st_mtime;
}

static pf_gs_status expected_status(const char *name)
{
    if (!strcmp(name, "OK")) {
        return PF_GS_OK;
    }
    if (!strcmp(name, "UNSUPPORTED")) {
        return PF_GS_UNSUPPORTED;
    }
    return PF_GS_CORRUPT;
}

static int unmatched_calls;

static int count_member(const char *game_id, void *context)
{
    (void)game_id;
    (void)context;
    unmatched_calls++;
    return 1;
}

static void test_shared_cases(const char *fixtures)
{
    char list_path[2048];
    char case_path[2048];
    char line[256];
    char name[64];
    char filename[64];
    char status_name[32];
    int count = 0;
    snprintf(list_path, sizeof list_path, "%s/cases.txt", fixtures);
    FILE *list = fopen(list_path, "r");
    CHECK(list != NULL);
    if (!list) {
        return;
    }
    while (fgets(line, sizeof line, list)) {
        CHECK(sscanf(line, "%63s %63s %31s", name, filename, status_name) == 3);
        snprintf(case_path, sizeof case_path, "%s/%s", fixtures, filename);
        clear_slots();
        snprintf(path, sizeof path, "%s/gaming-state.a", root);
        CHECK(copy_file(case_path, path));
        pf_gs_init(&state);
        uint64_t before = state.revision;
        pf_gs_status actual = pf_gs_load(&state, root);
        CHECK(actual == expected_status(status_name));
        CHECK((actual == PF_GS_OK) == (state.revision != before));
        count++;
    }
    fclose(list);
    CHECK(count == 45);
}

/* The over-size vector is built at run time so the repo does not carry a 1.2 MB file. */
static void test_oversize_file(void)
{
    clear_slots();
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    FILE *big = fopen(path, "wb");
    CHECK(big != NULL);
    if (!big) {
        return;
    }
    for (uint32_t i = 0; i <= PF_GS_MAX_FILE_SIZE; i++) {
        fputc('x', big);
    }
    CHECK(fclose(big) == 0);
    pf_gs_init(&state);
    CHECK(pf_gs_load(&state, root) == PF_GS_CORRUPT);
    /* A future header still wins over the v1 size bound: never overwrite it. */
    big = fopen(path, "wb");
    CHECK(big != NULL);
    if (!big) {
        return;
    }
    fputs("PFGS 2\n", big);
    for (uint32_t i = 0; i <= PF_GS_MAX_FILE_SIZE; i++) {
        fputc('x', big);
    }
    CHECK(fclose(big) == 0);
    CHECK(pf_gs_load(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(pf_gs_save(&state, root) == PF_GS_UNSUPPORTED);
    clear_slots();
}

static uint32_t slot_generation(const char *slot);

static uint32_t test_crc32(const char *text)
{
    uint32_t crc = 0xffffffffu;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        crc ^= *p;
        for (unsigned bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1u));
        }
    }
    return crc ^ 0xffffffffu;
}

/* Writes "<body>crc32 <hex>\n" into slot; body must end with LF. */
static void write_slot(const char *slot, const char *body)
{
    snprintf(path, sizeof path, "%s/%s", root, slot);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs(body, file);
        fprintf(file, "crc32 %08x\n", (unsigned)test_crc32(body));
        CHECK(fclose(file) == 0);
    }
}

static void test_play_count_saturates(void)
{
    pf_gs_init(&state);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    state.history[0].play_count = UINT32_MAX;
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(state.history_count == 1);
    CHECK(state.history[0].play_count == UINT32_MAX);
    CHECK(state.history[0].last_seq == 2);
    CHECK(state.next_seq == 3);
    /* next_seq 0 is reserved: recording must not assign it. */
    pf_gs_init(&state);
    state.next_seq = 0;
    restored = state;
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_FAILED) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
}

static void test_line_breaking_ids_rejected(void)
{
    static const char *bad[] = {
        "game:v1:main:7:a\nb.nes", "game:v1:main:7:a\rb.nes", "game:v1:main:7:ab.nes\n"
    };
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    restored = state;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(pf_gs_set_favorite(&state, bad[i], 1) == PF_GS_INVALID);
        assert_states_equal(&state, &restored);
        CHECK(pf_gs_record_play(&state, bad[i], PF_GS_SUCCESS) == PF_GS_INVALID);
        assert_states_equal(&state, &restored);
        CHECK(pf_gs_is_favorite(&state, bad[i]) == 0);
    }
    strcpy(state.favorites[0].game_id, bad[0]);
    CHECK(pf_gs_save(&state, root) == PF_GS_INVALID);
    /* last_seq 0 is reserved: a state carrying it is never written. */
    pf_gs_init(&state);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    state.history[0].last_seq = 0;
    CHECK(pf_gs_save(&state, root) == PF_GS_INVALID);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(access(path, F_OK) != 0);
    clear_slots();
}

static void max_game_id(char *out, size_t index)
{
    char relative[PF_STORAGE_MAX_RELATIVE + 1u];
    char root_id[PF_STORAGE_MAX_ROOT_ID + 1u];
    memset(root_id, 'a', PF_STORAGE_MAX_ROOT_ID);
    root_id[PF_STORAGE_MAX_ROOT_ID] = '\0';
    memset(relative, 'x', PF_STORAGE_MAX_RELATIVE);
    relative[PF_STORAGE_MAX_RELATIVE] = '\0';
    char digits[8];
    snprintf(digits, sizeof digits, "%04u", (unsigned)index);
    memcpy(relative, digits, 4);
    CHECK(pf_storage_game_id(root_id, 13, relative, PF_STORAGE_MAX_RELATIVE,
                             out, PF_GS_MAX_GAME_ID + 1u) == PF_STORAGE_OK);
    CHECK(strlen(out) == PF_GS_MAX_GAME_ID);
}

/* Every field at its widest: the saved file is exactly PF_GS_MAX_FILE_SIZE bytes. */
static void test_exact_max_file_size(void)
{
    struct stat info;
    clear_slots();
    pf_gs_init(&state);
    for (size_t i = 0; i < PF_GS_MAX_FAVORITES; i++) {
        max_game_id(state.favorites[i].game_id, i);
    }
    state.favorite_count = PF_GS_MAX_FAVORITES;
    for (size_t i = 0; i < PF_GS_MAX_HISTORY; i++) {
        max_game_id(state.history[i].game_id, PF_GS_MAX_FAVORITES + i);
        state.history[i].play_count = UINT32_MAX;
        state.history[i].last_seq = UINT32_MAX - 1u - (uint32_t)i;
    }
    state.history_count = PF_GS_MAX_HISTORY;
    state.next_seq = UINT32_MAX;
    write_slot("gaming-state.a", "PFGS 1\ngeneration 4294967294\nnext_seq 1\n");
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(stat(path, &info) == 0);
    CHECK((uint64_t)info.st_size == PF_GS_MAX_FILE_SIZE);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == UINT32_MAX);
    state.generation = UINT32_MAX;
    assert_payload_equal(&state, &restored);
    clear_slots();
}

static int fail_next_read;
static int fail_errno = EIO;

static ssize_t failing_read(int fd, void *data, size_t length)
{
    if (fail_next_read) {
        fail_next_read = 0;
        errno = fail_errno;
        return -1;
    }
    return read(fd, data, length);
}

static void test_read_permission_error_is_read_only(void)
{
    char body[256];
    clear_slots();
    snprintf(body, sizeof body, "PFGS 1\ngeneration 6\nnext_seq 1\nF %s\n", alpha);
    write_slot("gaming-state.a", body);
    snprintf(body, sizeof body, "PFGS 1\ngeneration 9\nnext_seq 1\nF %s\n", beta);
    write_slot("gaming-state.b", body);
    pf_gs_set_read_fn(failing_read);
    /* One errno table for every stage (stat, open, read): each entry is READ_ONLY. */
    const int read_only_errors[] = {EACCES, EPERM, EROFS};
    for (size_t i = 0; i < sizeof read_only_errors / sizeof read_only_errors[0]; i++) {
        fail_errno = read_only_errors[i];
        fail_next_read = 1;
        CHECK(pf_gs_load(&state, root) == PF_GS_FALLBACK);
        fail_next_read = 1;
        CHECK(pf_gs_save(&state, root) == PF_GS_READ_ONLY);
    }
    fail_errno = EIO;
    pf_gs_set_read_fn(NULL);
    CHECK(slot_generation("gaming-state.a") == 6);
    CHECK(slot_generation("gaming-state.b") == 9);
    clear_slots();
}

static void test_unterminated_ids_rejected(void)
{
    /* Heap-allocated so a sanitizer sees any read past the last ID array. */
    pf_gaming_state *heap = malloc(sizeof *heap);
    CHECK(heap != NULL);
    if (!heap) {
        return;
    }
    pf_gs_init(heap);
    heap->next_seq = PF_GS_MAX_HISTORY + 1u;
    heap->history_count = PF_GS_MAX_HISTORY;
    for (uint32_t i = 0; i < PF_GS_MAX_HISTORY; i++) {
        heap->history[i].play_count = 1;
        heap->history[i].last_seq = PF_GS_MAX_HISTORY - i;
        snprintf(heap->history[i].game_id, sizeof heap->history[i].game_id,
                 "game:v1:main:7:synthetic/h%u.nes", (unsigned)i);
    }
    pf_gs_history_entry *last = &heap->history[PF_GS_MAX_HISTORY - 1u];
    memset(last->game_id, 'x', sizeof last->game_id);
    memcpy(last->game_id, "game:v1:main:7:", 15);
    CHECK(pf_gs_set_favorite(heap, alpha, 1) == PF_GS_INVALID);
    CHECK(pf_gs_record_play(heap, alpha, PF_GS_SUCCESS) == PF_GS_INVALID);
    CHECK(pf_gs_save(heap, root) == PF_GS_INVALID);
    CHECK(heap->favorite_count == 0);
    /* Same for the favorites array. */
    pf_gs_init(heap);
    heap->favorite_count = PF_GS_MAX_FAVORITES;
    for (uint32_t i = 0; i < PF_GS_MAX_FAVORITES; i++) {
        snprintf(heap->favorites[i].game_id, sizeof heap->favorites[i].game_id,
                 "game:v1:main:7:synthetic/f%04u.nes", (unsigned)i);
    }
    pf_gs_favorite *tail = &heap->favorites[PF_GS_MAX_FAVORITES - 1u];
    memset(tail->game_id, 'z', sizeof tail->game_id);
    memcpy(tail->game_id, "game:v1:main:7:", 15);
    CHECK(pf_gs_set_favorite(heap, alpha, 0) == PF_GS_INVALID);
    CHECK(pf_gs_save(heap, root) == PF_GS_INVALID);
    pf_gs_unmatched unmatched = {7, 7};
    unmatched_calls = 0;
    CHECK(pf_gs_count_unmatched(heap, count_member, NULL, &unmatched) == PF_GS_INVALID);
    CHECK(unmatched_calls == 0);
    CHECK(unmatched.favorites_unmatched == 7 && unmatched.history_unmatched == 7);
    CHECK(pf_gs_is_favorite(heap, alpha) == 0);
    free(heap);
}

/* Counts above capacity must not make any read API index past the fixed arrays. */
static void test_read_apis_bound_counts(void)
{
    pf_gaming_state *heap = malloc(sizeof *heap);
    CHECK(heap != NULL);
    if (!heap) {
        return;
    }
    pf_gs_init(heap);
    CHECK(pf_gs_set_favorite(heap, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_record_play(heap, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    heap->favorite_count = 1000000u;
    heap->history_count = 1000000u;
    CHECK(pf_gs_is_favorite(heap, beta) == 0);
    CHECK(pf_gs_is_favorite(heap, alpha) == 0);
    /* A count above capacity reads as an empty list, never as a partial one. */
    CHECK(pf_gs_favorite_at(heap, 0) == NULL);
    CHECK(pf_gs_favorite_at(heap, PF_GS_MAX_FAVORITES - 1u) == NULL);
    CHECK(pf_gs_favorite_at(heap, PF_GS_MAX_FAVORITES) == NULL);
    CHECK(pf_gs_history_at(heap, 0) == NULL);
    CHECK(pf_gs_history_at(heap, PF_GS_MAX_HISTORY - 1u) == NULL);
    CHECK(pf_gs_history_at(heap, PF_GS_MAX_HISTORY) == NULL);
    pf_gs_unmatched unmatched = {7, 7};
    unmatched_calls = 0;
    CHECK(pf_gs_count_unmatched(heap, count_member, NULL, &unmatched) == PF_GS_INVALID);
    CHECK(unmatched_calls == 0);
    CHECK(unmatched.favorites_unmatched == 7 && unmatched.history_unmatched == 7);
    /* One above capacity is already empty. */
    heap->favorite_count = PF_GS_MAX_FAVORITES + 1u;
    heap->history_count = PF_GS_MAX_HISTORY + 1u;
    CHECK(pf_gs_favorite_at(heap, 0) == NULL);
    CHECK(pf_gs_history_at(heap, 0) == NULL);
    CHECK(pf_gs_is_favorite(heap, alpha) == 0);
    /* At exactly capacity the reads stay valid. */
    heap->favorite_count = PF_GS_MAX_FAVORITES;
    heap->history_count = PF_GS_MAX_HISTORY;
    CHECK(pf_gs_favorite_at(heap, PF_GS_MAX_FAVORITES - 1u) != NULL);
    CHECK(pf_gs_history_at(heap, PF_GS_MAX_HISTORY - 1u) != NULL);
    heap->favorite_count = 1u;
    heap->history_count = 1u;
    CHECK(pf_gs_is_favorite(heap, alpha) == 1);
    CHECK(pf_gs_favorite_at(heap, 0) != NULL);
    CHECK(pf_gs_favorite_at(heap, 1) == NULL);
    CHECK(pf_gs_history_at(heap, 0) != NULL);
    CHECK(pf_gs_history_at(heap, 1) == NULL);
    CHECK(pf_gs_count_unmatched(heap, count_member, NULL, &unmatched) == PF_GS_OK);
    CHECK(unmatched_calls == 2);
    free(heap);
}

/* A callback that grows the counts mid-scan must not extend the scan past the
 * counts validated on entry (context aliases the caller's state). */
static int grow_counts_member(const char *game_id, void *context)
{
    pf_gaming_state *state = context;
    (void)game_id;
    unmatched_calls++;
    state->favorite_count = PF_GS_MAX_FAVORITES + 1u;
    state->history_count = PF_GS_MAX_HISTORY + 1u;
    return 0;
}

static void test_count_unmatched_ignores_callback_mutation(void)
{
    pf_gaming_state *heap = malloc(sizeof *heap);
    CHECK(heap != NULL);
    if (!heap) {
        return;
    }
    pf_gs_init(heap);
    CHECK(pf_gs_set_favorite(heap, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_record_play(heap, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    pf_gs_unmatched unmatched = {7, 7};
    unmatched_calls = 0;
    CHECK(pf_gs_count_unmatched(heap, grow_counts_member, heap, &unmatched) == PF_GS_OK);
    CHECK(unmatched_calls == 2);
    CHECK(unmatched.favorites_unmatched == 1 && unmatched.history_unmatched == 1);
    free(heap);
}

static void test_read_error_beside_valid_slot(void)
{
    char body[256];
    struct stat before;
    struct stat after;
    clear_slots();
    snprintf(body, sizeof body, "PFGS 1\ngeneration 6\nnext_seq 1\nF %s\n", alpha);
    write_slot("gaming-state.a", body);
    snprintf(body, sizeof body, "PFGS 1\ngeneration 9\nnext_seq 1\nF %s\n", beta);
    write_slot("gaming-state.b", body);
    pf_gs_set_read_fn(failing_read);
    /* Slot A is read first: its read fails, B (the newer one) still loads. */
    fail_next_read = 1;
    CHECK(pf_gs_load(&state, root) == PF_GS_FALLBACK);
    CHECK(!strcmp(state.favorites[0].game_id, beta));
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(stat(path, &before) == 0);
    fail_next_read = 1;
    CHECK(pf_gs_save(&state, root) == PF_GS_IO);
    pf_gs_set_read_fn(NULL);
    CHECK(stat(path, &after) == 0);
    CHECK(before.st_ino == after.st_ino && same_mtime(&before, &after));
    CHECK(slot_generation("gaming-state.a") == 6);
    CHECK(slot_generation("gaming-state.b") == 9);
    clear_slots();
}

static void test_long_future_header(void)
{
    struct stat before;
    struct stat after;
    char body[256];
    clear_slots();
    snprintf(body, sizeof body, "PFGS 1\ngeneration 6\nnext_seq 1\nF %s\n", alpha);
    write_slot("gaming-state.a", body);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (!file) {
        return;
    }
    /* The header's LF lies past the bounded read window. */
    fputs("PFGS 2", file);
    for (uint32_t i = 0; i < PF_GS_MAX_FILE_SIZE; i++) {
        fputc('7', file);
    }
    fputs("\n", file);
    CHECK(fclose(file) == 0);
    CHECK(stat(path, &before) == 0);
    pf_gs_init(&state);
    CHECK(pf_gs_load(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(pf_gs_save(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(stat(path, &after) == 0);
    CHECK(before.st_ino == after.st_ino && before.st_size == after.st_size);
    CHECK(same_mtime(&before, &after));
    CHECK(slot_generation("gaming-state.a") == 6);
    clear_slots();
}

static void test_unavailable_root(void)
{
    char missing[640];
    struct stat info;
    snprintf(missing, sizeof missing, "%s/absent", root);
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    state.generation = 57;
    restored = state;
    CHECK(pf_gs_load(&state, missing) == PF_GS_IO);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_save(&state, missing) == PF_GS_IO);
    CHECK(stat(missing, &info) != 0);
    /* A regular file where the root should be is unavailable too. */
    clear_slots();
    write_slot("gaming-state.a", "PFGS 1\ngeneration 1\nnext_seq 1\n");
    snprintf(missing, sizeof missing, "%s/gaming-state.a", root);
    CHECK(pf_gs_load(&state, missing) == PF_GS_IO);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_save(&state, missing) == PF_GS_IO);
    clear_slots();
}

static void test_invalid_state_never_mutated(void)
{
    pf_gs_init(&state);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    state.history[0].play_count = 0;
    restored = state;
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    /* Unsorted favorites are rejected before an insert re-sorts them. */
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_OK);
    pf_gs_favorite first = state.favorites[0];
    state.favorites[0] = state.favorites[1];
    state.favorites[1] = first;
    restored = state;
    CHECK(pf_gs_set_favorite(&state, alpha, 0) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    /* A history entry at or past next_seq is rejected too. */
    pf_gs_init(&state);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    state.next_seq = 1;
    restored = state;
    CHECK(pf_gs_record_play(&state, beta, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_save(&state, root) == PF_GS_INVALID);
    /* Duplicate favorites are not strictly ordered: rejected, never re-sorted. */
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    state.favorites[1] = state.favorites[0];
    state.favorite_count = 2;
    restored = state;
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_set_favorite(&state, alpha, 0) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    clear_slots();
}

static void test_slot_selection_edges(void)
{
    struct stat before;
    struct stat after;
    char body_a[256];
    char body_b[256];
    snprintf(body_a, sizeof body_a, "PFGS 1\ngeneration 6\nnext_seq 1\nF %s\n", alpha);
    snprintf(body_b, sizeof body_b, "PFGS 1\ngeneration 6\nnext_seq 1\nF %s\n", beta);
    /* Equal generations: A is selected and the new generation goes to B. */
    clear_slots();
    write_slot("gaming-state.a", body_a);
    write_slot("gaming-state.b", body_b);
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.favorite_count == 1 && !strcmp(state.favorites[0].game_id, alpha));
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(state.revision != restored.revision);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    CHECK(slot_generation("gaming-state.a") == 6);
    CHECK(slot_generation("gaming-state.b") == 7);
    /* A future slot next to a valid one blocks load and save; nothing is rewritten. */
    clear_slots();
    write_slot("gaming-state.a", body_a);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("PFGS 2\n", file);
        CHECK(fclose(file) == 0);
    }
    CHECK(stat(path, &before) == 0);
    CHECK(pf_gs_load(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(pf_gs_save(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(stat(path, &after) == 0);
    CHECK(before.st_size == after.st_size && same_mtime(&before, &after));
    CHECK(slot_generation("gaming-state.a") == 6);
    /* An unreadable slot may hold the newest data: FALLBACK on load, save refuses. */
    if (geteuid() != 0) {
        clear_slots();
        write_slot("gaming-state.a", body_a);
        write_slot("gaming-state.b", body_b);
        snprintf(path, sizeof path, "%s/gaming-state.b", root);
        CHECK(chmod(path, 0) == 0);
        CHECK(stat(path, &before) == 0);
        CHECK(pf_gs_load(&state, root) == PF_GS_FALLBACK);
        CHECK(!strcmp(state.favorites[0].game_id, alpha));
        CHECK(pf_gs_save(&state, root) == PF_GS_READ_ONLY);
        CHECK(stat(path, &after) == 0);
        CHECK(same_mtime(&before, &after));
        CHECK(slot_generation("gaming-state.a") == 6);
        CHECK(chmod(path, 0600) == 0);
        /* Same rule with the orientation swapped: A unreadable, B valid. */
        clear_slots();
        write_slot("gaming-state.a", body_a);
        write_slot("gaming-state.b", body_b);
        snprintf(path, sizeof path, "%s/gaming-state.a", root);
        CHECK(chmod(path, 0) == 0);
        CHECK(stat(path, &before) == 0);
        CHECK(pf_gs_load(&state, root) == PF_GS_FALLBACK);
        CHECK(!strcmp(state.favorites[0].game_id, beta));
        CHECK(pf_gs_save(&state, root) == PF_GS_READ_ONLY);
        CHECK(stat(path, &after) == 0);
        CHECK(before.st_ino == after.st_ino && same_mtime(&before, &after));
        CHECK(slot_generation("gaming-state.b") == 6);
        CHECK(chmod(path, 0600) == 0);
    }
    clear_slots();
}

static void test_restart_outcomes_and_rom(void)
{
    clear_slots();
    pf_gs_init(&state);
    CHECK(pf_gs_load(&state, root) == PF_GS_EMPTY);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    state.generation = 55;
    restored = state;
    CHECK(pf_gs_record_play(&state, beta, PF_GS_FAILED) == PF_GS_OK);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_CANCELLED) == PF_GS_OK);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    pf_gs_init(&restored);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 1 && restored.favorite_count == 1);
    CHECK(restored.history_count == 1 && restored.history[0].play_count == 1);
    uint64_t before = restored.revision;
    CHECK(pf_gs_record_play(&restored, beta, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(restored.history[0].play_count == 2);
    CHECK(restored.revision != before);
}

static void test_favorite_and_id_bounds(void)
{
    char root_id[33];
    char long_path[1025];
    char game_id[PF_GS_MAX_GAME_ID + 2u];
    pf_gs_init(&state);
    for (size_t i = 0; i < PF_GS_MAX_FAVORITES; i++) {
        char relative[64];
        snprintf(relative, sizeof relative, "fav/%04u.nes", (unsigned)i);
        CHECK(pf_storage_game_id("main", 7, relative, strlen(relative),
                                 game_id, sizeof game_id) == PF_STORAGE_OK);
        CHECK(pf_gs_set_favorite(&state, game_id, 1) == PF_GS_OK);
    }
    CHECK(state.favorite_count == PF_GS_MAX_FAVORITES);
    uint64_t before = state.revision;
    CHECK(pf_gs_set_favorite(&state, "game:v1:main:7:extra.nes", 1) == PF_GS_INVALID);
    CHECK(state.revision == before);
    CHECK(state.favorite_count == PF_GS_MAX_FAVORITES);
    memset(root_id, 'a', 32);
    root_id[32] = '\0';
    memset(long_path, 'x', 1023);
    long_path[1023] = '\0';
    pf_gs_init(&state);
    CHECK(pf_storage_game_id(root_id, 13, long_path, 1023,
                             game_id, sizeof game_id) == PF_STORAGE_OK);
    CHECK(strlen(game_id) == PF_GS_MAX_GAME_ID);
    CHECK(pf_gs_set_favorite(&state, game_id, 1) == PF_GS_OK);
    long_path[1023] = 'x';
    long_path[1024] = '\0';
    CHECK(pf_storage_game_id(root_id, 13, long_path, 1024,
                             game_id, sizeof game_id) == PF_STORAGE_INVALID);
}

static void test_history_eviction_and_overflow(void)
{
    char game_id[PF_GS_MAX_GAME_ID + 1u];
    char relative[64];
    pf_gs_init(&state);
    for (size_t i = 0; i < PF_GS_MAX_HISTORY; i++) {
        snprintf(relative, sizeof relative, "hist/%03u.nes", (unsigned)i);
        CHECK(pf_storage_game_id("main", 7, relative, strlen(relative),
                                 game_id, sizeof game_id) == PF_STORAGE_OK);
        CHECK(pf_gs_record_play(&state, game_id, PF_GS_SUCCESS) == PF_GS_OK);
    }
    CHECK(state.history_count == PF_GS_MAX_HISTORY);
    snprintf(relative, sizeof relative, "hist/extra.nes");
    CHECK(pf_storage_game_id("main", 7, relative, strlen(relative),
                             game_id, sizeof game_id) == PF_STORAGE_OK);
    uint64_t before = state.revision;
    CHECK(pf_gs_record_play(&state, game_id, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(state.revision != before);
    CHECK(state.history_count == PF_GS_MAX_HISTORY);
    CHECK(strcmp(state.history[PF_GS_MAX_HISTORY - 1u].game_id,
                 "game:v1:main:7:hist/001.nes") == 0);
    CHECK(strcmp(state.history[0].game_id, game_id) == 0);
    state.next_seq = UINT32_MAX;
    state.generation = 17;
    restored = state;
    CHECK(pf_gs_record_play(&state, game_id, PF_GS_SUCCESS) == PF_GS_OVERFLOW);
    assert_states_equal(&state, &restored);
}

static uint32_t slot_generation(const char *slot)
{
    char first[16];
    char third[16];
    unsigned schema;
    unsigned generation;
    snprintf(path, sizeof path, "%s/%s", root, slot);
    FILE *file = fopen(path, "r");
    if (!file) {
        return 0;
    }
    int fields = fscanf(file, "%15s %u %15s %u", first, &schema, third,
                        &generation);
    fclose(file);
    return fields == 4 && !strcmp(first, "PFGS") && !strcmp(third, "generation") ?
        generation : 0;
}

static void test_generations_and_corruption(void)
{
    struct stat before_a;
    struct stat before_b;
    struct stat after_a;
    struct stat after_b;
    unsigned char *a_before = NULL;
    unsigned char *b_before = NULL;
    unsigned char *a_after = NULL;
    unsigned char *b_after = NULL;
    size_t a_before_len = 0;
    size_t b_before_len = 0;
    size_t a_after_len = 0;
    size_t b_after_len = 0;
    clear_slots();
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    for (uint32_t expected = 1; expected <= 4; expected++) {
        CHECK(pf_gs_save(&state, root) == PF_GS_OK);
        CHECK(slot_generation(expected % 2u ? "gaming-state.a" : "gaming-state.b") ==
              expected);
        if (expected > 1u) {
            CHECK(slot_generation(expected % 2u ? "gaming-state.b" :
                                  "gaming-state.a") == expected - 1u);
        }
        pf_gs_init(&restored);
        CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
        CHECK(restored.generation == expected);
    }
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(stat(path, &before_a) == 0);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(stat(path, &before_b) == 0);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("broken\n", file);
        fclose(file);
    }
    CHECK(pf_gs_load(&restored, root) == PF_GS_FALLBACK);
    CHECK(restored.generation == 4);
    CHECK(pf_gs_save(&restored, root) == PF_GS_OK);
    CHECK(slot_generation("gaming-state.a") == 5);
    CHECK(slot_generation("gaming-state.b") == 4);
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.generation == 5);
    clear_slots();
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("bad a\n", file);
        fclose(file);
    }
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("bad b\n", file);
        fclose(file);
    }
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(read_file(path, &a_before, &a_before_len));
    CHECK(stat(path, &before_a) == 0);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(read_file(path, &b_before, &b_before_len));
    CHECK(stat(path, &before_b) == 0);
    CHECK(pf_gs_load(&state, root) == PF_GS_CORRUPT);
    CHECK(pf_gs_save(&state, root) == PF_GS_CORRUPT);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(read_file(path, &a_after, &a_after_len));
    CHECK(stat(path, &after_a) == 0);
    CHECK(a_before_len == a_after_len);
    CHECK(!memcmp(a_before, a_after, a_before_len));
    CHECK(same_mtime(&before_a, &after_a));
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(read_file(path, &b_after, &b_after_len));
    CHECK(stat(path, &after_b) == 0);
    CHECK(b_before_len == b_after_len);
    CHECK(!memcmp(b_before, b_after, b_before_len));
    CHECK(same_mtime(&before_b, &after_b));
    free(a_before);
    free(a_after);
    free(b_before);
    free(b_after);
}

static int member_alpha(const char *game_id, void *context)
{
    (void)context;
    return strcmp(game_id, alpha) == 0;
}

static void test_unmatched_and_argument_validation(void)
{
    pf_gs_unmatched unmatched = {0, 0};
    clear_slots();
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_OK);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(pf_gs_count_unmatched(&state, member_alpha, NULL, &unmatched) == PF_GS_OK);
    CHECK(unmatched.favorites_unmatched == 1 && unmatched.history_unmatched == 1);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    pf_gs_init(&restored);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.favorite_count == 2 && restored.history_count == 1);
    CHECK(pf_gs_count_unmatched(&restored, member_alpha, NULL, &unmatched) == PF_GS_OK);
    CHECK(unmatched.favorites_unmatched == 1 && unmatched.history_unmatched == 1);

    restored = state;
    CHECK(pf_gs_load(NULL, root) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_load(&restored, NULL) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_load(&restored, "") == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_set_favorite(NULL, alpha, 1) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_set_favorite(&restored, NULL, 1) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_set_favorite(&restored, "bad", 1) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_set_favorite(&restored, alpha, 2) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    int bad_enabled[] = {-1, INT_MIN, INT_MAX};
    for (size_t i = 0; i < sizeof bad_enabled / sizeof bad_enabled[0]; i++) {
        CHECK(pf_gs_set_favorite(&restored, alpha, bad_enabled[i]) == PF_GS_INVALID);
        assert_states_equal(&restored, &state);
    }
    CHECK(pf_gs_record_play(NULL, alpha, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_record_play(&restored, NULL, PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_record_play(&restored, "bad", PF_GS_SUCCESS) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_record_play(&restored, alpha, (pf_gs_outcome)99) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    int bad_outcomes[] = {-1, 3, INT_MIN, INT_MAX};
    for (size_t i = 0; i < sizeof bad_outcomes / sizeof bad_outcomes[0]; i++) {
        CHECK(pf_gs_record_play(&restored, alpha,
                                (pf_gs_outcome)bad_outcomes[i]) == PF_GS_INVALID);
        assert_states_equal(&restored, &state);
    }
    CHECK(pf_gs_favorite_at(NULL, 0) == NULL);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_favorite_at(&restored, restored.favorite_count) == NULL);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_history_at(NULL, 0) == NULL);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_history_at(&restored, restored.history_count) == NULL);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_count_unmatched(NULL, member_alpha, NULL, &unmatched) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_count_unmatched(&restored, NULL, NULL, &unmatched) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_count_unmatched(&restored, member_alpha, NULL, NULL) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_save(NULL, root) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_save(&restored, NULL) == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_save(&restored, "") == PF_GS_INVALID);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_is_favorite(NULL, alpha) == 0);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_is_favorite(&restored, NULL) == 0);
    assert_states_equal(&restored, &state);
    CHECK(pf_gs_is_favorite(&restored, "invalid") == 0);
    assert_states_equal(&restored, &state);
    CHECK(unmatched.favorites_unmatched == 1 && unmatched.history_unmatched == 1);
}

static int traced_mkstemp(char *pattern)
{
    return mkstemp(pattern);
}

static ssize_t traced_write(int fd, const void *data, size_t size)
{
    if (fail_write) {
        errno = EIO;
        return -1;
    }
    return write(fd, data, size);
}

static int traced_fsync(int fd)
{
    fsync_calls++;
    if (fail_fsync_call == fsync_calls) {
        errno = EIO;
        return -1;
    }
    return fsync(fd);
}

static int traced_rename(const char *from, const char *to)
{
    if (fail_rename) {
        errno = EIO;
        return -1;
    }
    return rename(from, to);
}

static int traced_open_dir(const char *directory)
{
    return open(directory, O_RDONLY);
}

static const pf_storage_ops fault_ops = {
    traced_mkstemp, traced_write, traced_fsync, traced_rename, traced_open_dir
};

static void test_storage_faults_and_read_only(void)
{
    clear_slots();
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 1);
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_OK);
    pf_storage_set_ops(&fault_ops);
    fail_write = 1;
    CHECK(pf_gs_save(&state, root) == PF_GS_IO);
    fail_write = 0;
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 1);
    fail_rename = 1;
    CHECK(pf_gs_save(&state, root) == PF_GS_IO);
    fail_rename = 0;
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 1);
    fsync_calls = 0;
    fail_fsync_call = 1;
    CHECK(pf_gs_save(&state, root) == PF_GS_IO);
    fail_fsync_call = 0;
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 1);
    fsync_calls = 0;
    fail_fsync_call = 2;
    CHECK(pf_gs_save(&state, root) == PF_GS_IO);
    fail_fsync_call = 0;
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation == 2);
    pf_storage_set_ops(NULL);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.generation >= 1 && restored.favorite_count >= 1);

    clear_slots();
    CHECK(chmod(root, 0555) == 0);
    CHECK(pf_gs_save(&state, root) == PF_GS_READ_ONLY);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(access(path, F_OK) != 0);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(access(path, F_OK) != 0);
    CHECK(chmod(root, 0700) == 0);
}

static void test_future_schema_and_generation_overflow(const char *fixtures)
{
    char target[2048];
    struct stat before;
    struct stat after;
    unsigned char *old = NULL;
    unsigned char *now = NULL;
    size_t old_length = 0;
    size_t now_length = 0;
    clear_slots();
    snprintf(path, sizeof path, "%s/generation-max.pfgs", fixtures);
    snprintf(target, sizeof target, "%s/gaming-state.a", root);
    CHECK(copy_file(path, target));
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.generation == UINT32_MAX);
    restored = state;
    CHECK(pf_gs_save(&state, root) == PF_GS_OVERFLOW);
    assert_states_equal(&state, &restored);

    clear_slots();
    snprintf(target, sizeof target, "%s/gaming-state.a", root);
    FILE *file = fopen(target, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("PFGS 2\n", file);
        fclose(file);
    }
    CHECK(read_file(target, &old, &old_length));
    CHECK(stat(target, &before) == 0);
    pf_gs_init(&state);
    CHECK(pf_gs_save(&state, root) == PF_GS_UNSUPPORTED);
    CHECK(read_file(target, &now, &now_length));
    CHECK(stat(target, &after) == 0);
    CHECK(old_length == now_length);
    CHECK(!memcmp(old, now, old_length));
    CHECK(same_mtime(&before, &after));
    free(old);
    free(now);
}

static void test_revision(void)
{
    clear_slots();
    pf_gs_init(&state);
    uint64_t before = state.revision;
    pf_gs_init(&state);
    CHECK(state.revision > before);
    before = state.revision;
    pf_gs_free(&state);
    CHECK(state.revision > before);

    before = state.revision;
    CHECK(pf_gs_load(&state, root) == PF_GS_EMPTY);
    CHECK(state.revision > before);
    before = state.revision;
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(state.revision > before);
    before = state.revision;
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(state.revision == before);
    CHECK(pf_gs_set_favorite(&state, alpha, 0) == PF_GS_OK);
    CHECK(state.revision > before);
    before = state.revision;
    CHECK(pf_gs_set_favorite(&state, alpha, 0) == PF_GS_OK);
    CHECK(state.revision == before);
    CHECK(pf_gs_record_play(&state, alpha, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(state.revision > before);
    before = state.revision;
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    CHECK(state.revision == before);
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.revision > before);
    before = state.revision;
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.revision > before);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(pf_gs_load(&state, root) == PF_GS_OK);
    CHECK(state.generation == restored.generation);
    CHECK(state.revision != restored.revision);
    before = state.revision;
    write_slot("gaming-state.b", "bad slot\n");
    state.next_seq = 0;
    CHECK(pf_gs_load(&state, root) == PF_GS_FALLBACK);
    CHECK(state.revision > before);
    CHECK(state.next_seq == 2);
    clear_slots();
}

/* First allocations in the test binary, seeded two steps before zero. */
static void test_revision_wrap(void)
{
    pf_gs_init(&state);
    CHECK(state.revision == UINT64_MAX);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(state.revision == 0);
    CHECK(pf_gs_set_favorite(&state, alpha, 0) == PF_GS_OK);
    CHECK(state.revision == 1);
}

static void test_init_free_and_invalid_game_ids(void)
{
    pf_gs_init(NULL);
    pf_gs_free(NULL);
    pf_gs_init(&state);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_SUCCESS) == PF_GS_OK);
    restored = state;
    CHECK(pf_gs_set_favorite(&state, "game:v1:Bad:0:x", 1) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_set_favorite(&state, "game:v1:main:99:x", 1) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
    CHECK(pf_gs_set_favorite(&state, "game:v1:main:0:", 1) == PF_GS_INVALID);
    assert_states_equal(&state, &restored);
}

int main(int argc, char **argv)
{
    const char *temporary = getenv("TMPDIR");
    char rom_dir[2048];
    unsigned char *rom_after = NULL;
    size_t rom_after_len = 0;
    int fd;
    if (argc != 2 || access(argv[1], R_OK) != 0) {
        return 2;
    }
    if (!temporary || !*temporary) {
        temporary = "/tmp";
    }
    if (snprintf(root, sizeof root, "%s/pf-gs-test-XXXXXX", temporary) >=
        (int)sizeof root) {
        return 2;
    }
    fd = mkstemp(root);
    if (fd < 0 || close(fd) != 0 || unlink(root) != 0 || mkdir(root, 0700) != 0) {
        return 2;
    }
    snprintf(rom_dir, sizeof rom_dir, "%s/roms", root);
    CHECK(mkdir(rom_dir, 0700) == 0);
    snprintf(rom_path, sizeof rom_path, "%s/synthetic.bin", rom_dir);
    FILE *rom = fopen(rom_path, "wb");
    CHECK(rom != NULL);
    if (rom) {
        CHECK(fwrite(rom_bytes, 1, sizeof rom_bytes - 1u, rom) == sizeof rom_bytes - 1u);
        CHECK(fclose(rom) == 0);
    }
    test_revision_wrap();
    test_shared_cases(argv[1]);
    test_restart_outcomes_and_rom();
    test_favorite_and_id_bounds();
    test_history_eviction_and_overflow();
    test_oversize_file();
    test_play_count_saturates();
    test_line_breaking_ids_rejected();
    test_exact_max_file_size();
    test_slot_selection_edges();
    test_long_future_header();
    test_read_error_beside_valid_slot();
    test_read_permission_error_is_read_only();
    test_unterminated_ids_rejected();
    test_read_apis_bound_counts();
    test_count_unmatched_ignores_callback_mutation();
    test_unavailable_root();
    test_invalid_state_never_mutated();
    test_generations_and_corruption();
    test_unmatched_and_argument_validation();
    test_storage_faults_and_read_only();
    test_future_schema_and_generation_overflow(argv[1]);
    test_revision();
    test_init_free_and_invalid_game_ids();
    CHECK(read_file(rom_path, &rom_after, &rom_after_len));
    CHECK(rom_after_len == sizeof rom_bytes - 1u);
    CHECK(!memcmp(rom_after, rom_bytes, rom_after_len));
    free(rom_after);
    clear_slots();
    CHECK(unlink(rom_path) == 0);
    CHECK(rmdir(rom_dir) == 0);
    CHECK(rmdir(root) == 0);
    printf("gaming-state-test: %d failure(s), %d assertion(s)\n", failures, checks);
    return failures ? 1 : 0;
}
