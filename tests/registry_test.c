#define _FILE_OFFSET_BITS 64
#include "pf_registry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t checks;
#define CHECK(test) do { \
    ++checks; \
    if (!(test)) { \
        fprintf(stderr, "FAIL %s:%d %s\n", __func__, __LINE__, #test); \
        exit(1); \
    } \
} while (0)

static unsigned char golden[1688];
static unsigned char mutated[sizeof golden + 1];

static void test_golden(void) {
    pf_registry view;
    pf_registry_entry row;
    CHECK(pf_registry_open(&view, golden, sizeof golden) == PF_REGISTRY_OK);
    CHECK(view.count == 2);
    CHECK(pf_registry_get(&view, 0, &row));
    CHECK(strcmp(row.directory, "a.one") == 0);
    CHECK(strcmp(row.id, "a.one") == 0);
    CHECK(strcmp(row.name, "Démo🎮") == 0);
    CHECK(strcmp(row.version, "1.2.3-beta.1+test") == 0);
    CHECK(strcmp(row.entrypoint, "bin/é") == 0);
    CHECK(row.state == PF_APP_OK);
    CHECK(row.reason == PF_REASON_NONE);
    CHECK(row.required == (PF_CAP_DISPLAY | PF_CAP_NETWORK_CLIENT));
    CHECK(pf_registry_get(&view, 1, &row));
    CHECK(row.state == PF_APP_DISABLED);
    CHECK(row.reason == PF_REASON_MARKER);
    CHECK(row.required == PF_CAP_INPUT);
    CHECK(!pf_registry_get(&view, 2, &row));
    CHECK(!pf_registry_get(&view, UINT32_MAX, &row));
    CHECK(!pf_registry_get(NULL, 0, &row));
    CHECK(!pf_registry_get(&view, 0, NULL));
    CHECK(pf_registry_open(NULL, golden, sizeof golden) == PF_REGISTRY_INVALID);
    CHECK(pf_registry_open(&view, NULL, 0) == PF_REGISTRY_INVALID);
    CHECK(view.count == 0);
    CHECK(view.data == NULL);
    CHECK(!pf_registry_get(&view, 0, &row));
}

static uint32_t next_random(uint32_t *seed) {
    *seed = *seed * UINT32_C(1664525) + UINT32_C(1013904223);
    return *seed;
}

static void test_fuzz(void) {
    uint32_t seed = 0x50464131u;
    pf_registry view;
    pf_registry_entry row;
    unsigned accepted = 0;
    for (unsigned i = 0; i < 4000; ++i) {
        size_t length = sizeof golden;
        memcpy(mutated, golden, length);
        unsigned changes = 1 + next_random(&seed) % 4;
        for (unsigned j = 0; j < changes; ++j) {
            unsigned offset = next_random(&seed) % sizeof golden;
            mutated[offset] ^= 1u << (next_random(&seed) % 8);
        }
        if (i % 7 == 0) {
            length = next_random(&seed) % (sizeof mutated + 1);
        }
        /* Deliberately unaligned. ASan sees the exact end even on truncated inputs. */
        unsigned char *allocation = malloc(length + 1);
        CHECK(allocation != NULL);
        memcpy(allocation + 1, mutated, length);
        pf_registry_status status = pf_registry_open(&view, allocation + 1, length);
        if (status == PF_REGISTRY_OK) {
            ++accepted;
            for (unsigned j = 0; j < view.count; ++j) {
                CHECK(pf_registry_get(&view, j, &row));
                CHECK(strlen(row.name) <= 128);
            }
        } else {
            CHECK(view.count == 0);
            CHECK(view.data == NULL);
        }
        free(allocation);
    }
    printf("registry fuzz: 4000 mutations, %u accepted\n", accepted);
}

int main(int argc, char **argv) {
    char path[1024];
    CHECK(argc == 2);
    int n = snprintf(path, sizeof path, "%s/golden.pfa", argv[1]);
    CHECK(n > 0 && (size_t)n < sizeof path);
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    CHECK(fread(golden, 1, sizeof golden, file) == sizeof golden);
    CHECK(fgetc(file) == EOF);
    CHECK(fclose(file) == 0);
    test_golden();
    test_fuzz();
    printf("registry: %zu assertions\n", checks);
    return 0;
}
