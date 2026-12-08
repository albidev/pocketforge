#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "pf_metadata.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *test;
static unsigned checks;

#define CHECK(expr) do { \
    ++checks; \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", test, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

static size_t load(const char *dir, const char *name, const char *suffix,
                   unsigned char *buf, size_t capacity) {
    char path[2048];
    int written = snprintf(path, sizeof(path), "%s/%s%s", dir, name, suffix);
    CHECK(written > 0 && (size_t)written < sizeof(path));
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    struct stat info;
    CHECK(fd >= 0 && !fstat(fd, &info) && S_ISREG(info.st_mode));
    FILE *stream = fdopen(fd, "rb");
    CHECK(stream != NULL);
    size_t size = fread(buf, 1, capacity, stream);
    CHECK(size < capacity && feof(stream));
    CHECK(!fclose(stream));
    return size;
}

static unsigned little16(const unsigned char *p) {
    return p[0] + 256u * p[1];
}

static void probe(const unsigned char *blob, size_t size, const unsigned char *cat, size_t length,
                  unsigned expected) {
    pf_metadata view = {blob, 42};
    CHECK(pf_metadata_open(&view, blob, size, cat, length) == expected);
    if (expected) {
        CHECK(view.data == NULL && view.count == 0);
        return;
    }
    CHECK(view.data == blob && view.count == (size - 41) / 29);
    pf_metadata_entry entry;
    for (unsigned i = 0; i < view.count; ++i) {
        const unsigned char *r = blob + 41 + i * 29;
        CHECK(pf_metadata_get(&view, i, &entry));
        CHECK(entry.flags == r[0] && entry.regions == r[1]);
        CHECK(!memcmp(entry.languages, r + 2, 23));
        CHECK(entry.parent == little16(r + 25));
    }
    CHECK(!pf_metadata_get(&view, view.count, &entry));
    CHECK(!pf_metadata_get(&view, UINT32_MAX, &entry));
    CHECK(!pf_metadata_get(NULL, 0, &entry));
    CHECK(!pf_metadata_get(&view, 0, NULL));
}

int main(int argc, char **argv) {
    test = "fixture directory";
    CHECK(argc == 2);
    unsigned char cases[4096];
    size_t size = load(argv[1], "cases", "", cases, sizeof(cases));
    cases[size] = 0;
    unsigned vectors = 0;
    unsigned char storage[1024], pfc[1024];
    unsigned char *blob = storage + 1;
    for (char *line = strtok((char *)cases, "\n"); line; line = strtok(NULL, "\n")) {
        char name[64];
        unsigned expected;
        CHECK(sscanf(line, "%63s %u", name, &expected) == 2);
        test = line;
        size = load(argv[1], name, ".pfm", blob, sizeof(storage) - 1);
        size_t length = load(argv[1], name, ".pfc", pfc + 1, sizeof(pfc) - 1);
        probe(blob, size, pfc + 1, length, expected);
        ++vectors;
    }
    test = "seeded fuzz";
    size = load(argv[1], "golden", ".pfm", blob, sizeof(storage) - 1);
    size_t length = load(argv[1], "golden", ".pfc", pfc, sizeof(pfc));
    unsigned char statuses[4001];
    CHECK(load(argv[1], "fuzz", ".bin", statuses, sizeof(statuses)) == 4000);
    uint32_t seed = 2608;
    for (unsigned i = 0; i < 4000; ++i) {
        seed = 1664525u * seed + 1013904223u;
        uint8_t bit = (uint8_t)(1u << (seed >> 29));
        blob[seed % size] ^= bit;
        probe(blob, size, pfc, length, statuses[i]);
        blob[seed % size] ^= bit;
    }
    test = "null arguments";
    CHECK(pf_metadata_open(NULL, blob, size, pfc, length) == PF_METADATA_INVALID);
    probe(NULL, 0, pfc, length, PF_METADATA_INVALID);
    probe(blob, size, NULL, 0, PF_METADATA_CATALOG_MISMATCH);
    printf("PFM1: %u vectors, 4000 seeded parity iterations, %u checks\n", vectors, checks);
    return 0;
}
