#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_gaming_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
static int checks;
#define CHECK(value) do { checks++; if (!(value)) { \
    fprintf(stderr, "CHECK failed at %d: %s\n", __LINE__, #value); failures++; \
} } while (0)

int main(int argc, char **argv)
{
    char root[512];
    char path[1024];
    const char *temporary = getenv("TMPDIR");
    int temporary_fd;
    const char *alpha = "game:v1:main:7:synthetic/alpha.nes";
    const char *beta = "game:v1:main:4:synthetic/beta.gba";
    pf_gaming_state state;
    pf_gaming_state restored;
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
    temporary_fd = mkstemp(root);
    if (temporary_fd < 0 || close(temporary_fd) != 0 || unlink(root) != 0 ||
        mkdir(root, 0700) != 0) {
        return 2;
    }
    pf_gs_init(&state);
    CHECK(pf_gs_load(&state, root) == PF_GS_EMPTY);
    CHECK(pf_gs_set_favorite(&state, alpha, 1) == PF_GS_OK);
    CHECK(pf_gs_set_favorite(&state, beta, 1) == PF_GS_OK);
    CHECK(pf_gs_is_favorite(&state, alpha));
    CHECK(pf_gs_record_play(&state, beta, PF_GS_FAILED) == PF_GS_OK);
    CHECK(state.history_count == 0 && state.next_seq == 1);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_CANCELLED) == PF_GS_OK);
    CHECK(state.history_count == 0 && state.next_seq == 1);
    CHECK(pf_gs_record_play(&state, beta, PF_GS_SUCCESS) == PF_GS_OK);
    CHECK(state.history_count == 1 && state.next_seq == 2);
    CHECK(pf_gs_save(&state, root) == PF_GS_OK);
    pf_gs_init(&restored);
    CHECK(pf_gs_load(&restored, root) == PF_GS_OK);
    CHECK(restored.favorite_count == 2 && restored.history_count == 1);
    CHECK(pf_gs_is_favorite(&restored, alpha));
    CHECK(pf_gs_history_at(&restored, 0)->play_count == 1);
    CHECK(pf_gs_save(&restored, root) == PF_GS_OK);
    CHECK(pf_gs_save(&restored, root) == PF_GS_OK);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    CHECK(access(path, F_OK) == 0);
    FILE *corrupt = fopen(path, "wb");
    CHECK(corrupt != NULL);
    if (corrupt) {
        fputs("corrupt\n", corrupt);
        fclose(corrupt);
    }
    CHECK(pf_gs_load(&restored, root) == PF_GS_FALLBACK);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    CHECK(access(path, F_OK) == 0);
    FILE *future = fopen(path, "wb");
    CHECK(future != NULL);
    if (future) {
        fputs("PFGS 2\n", future);
        fclose(future);
    }
    CHECK(pf_gs_save(&restored, root) == PF_GS_UNSUPPORTED);
    CHECK(pf_gs_set_favorite(&restored, "bad-id", 1) == PF_GS_INVALID);
    CHECK(restored.favorite_count == 2);
    CHECK(pf_gs_record_play(&restored, beta, (pf_gs_outcome)99) == PF_GS_INVALID);
    CHECK(restored.history_count == 1);
    CHECK(pf_gs_save(&restored, "/path/that/does/not/exist") == PF_GS_IO);
    pf_gs_free(&state);
    pf_gs_free(&restored);
    snprintf(path, sizeof path, "%s/gaming-state.a", root);
    unlink(path);
    snprintf(path, sizeof path, "%s/gaming-state.b", root);
    unlink(path);
    CHECK(rmdir(root) == 0);
    printf("gaming-state-test: %d failure(s), %d assertion(s)\n", failures, checks);
    return failures ? 1 : 0;
}
