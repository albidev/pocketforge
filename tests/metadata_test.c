#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "pf_metadata.h"
#include "../sdk/src/metadata_digest.h"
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

static void load_hex(const char *dir, const char *name, const char *suffix,
                     unsigned char *out, size_t count) {
    unsigned char text[2048];
    size_t n = load(dir, name, suffix, text, sizeof(text));
    text[n] = 0;
    size_t used = 0;
    for (size_t i = 0; i < n;) {
        if (text[i] == '\n') {
            ++i;
            continue;
        }
        unsigned value;
        CHECK(used < count && i + 1 < n && sscanf((char *)text + i, "%2x", &value) == 1);
        out[used++] = (unsigned char)value;
        i += 2;
    }
    CHECK(used == count);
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

static void put32(unsigned char *p, unsigned value) {
    for (unsigned j = 0; j < 4; ++j) {
        p[j] = (unsigned char)(value >> (8 * j));
    }
}

static void test_bounds(const char *dir, unsigned count) {
    test = "record count and maximum depth";
    unsigned pool = 16 + 16 * count;
    unsigned length = pool + 8 * count;
    unsigned char *pfc = calloc(1, length);
    unsigned size = 41 + count * 29;
    unsigned char *blob = calloc(1, size);
    CHECK(blob && pfc);
    memcpy(pfc, "PFC1", 4);
    put32(pfc + 4, count);
    put32(pfc + 8, pool);
    put32(pfc + 12, 8 * count);
    memcpy(blob, "PFM1\n", 5);
    put32(blob + 5, count);
    const char *name = count == 65535 ? "max65535" : "max65536";
    load_hex(dir, name, ".sha", blob + 9, 32);
    for (unsigned i = 0; i < count; ++i) {
        unsigned char *rec = pfc + 16 + 16 * i;
        put32(rec + 4, 2);
        put32(rec + 8, 8 * i);
        put32(rec + 12, 8 * i + 2);
        unsigned char *strings = pfc + pool + 8 * i;
        strings[0] = 'X';
        CHECK(snprintf((char *)strings + 2, 6, "%05u", i) == 5);
        unsigned char *r = blob + 41 + i * 29;
        unsigned depth = count == 65535 ? count - 1 - i : i;
        unsigned parent = count == 65535 ? i + 1 : i - 1;
        r[0] = depth ? 7 : 3;
        put32(r + 25, (depth << 16) | (depth ? parent : 65535u));
    }
    probe(blob, size, pfc, length, count == 65535 ? PF_METADATA_OK : PF_METADATA_INVALID);
    if (count == 65536) {
        memset(blob, 'X', 41 + 29 * 65535 + 1);
        probe(blob, 41 + 29 * 65535 + 1, pfc, length, PF_METADATA_INVALID);
        memcpy(blob, "PFM123456789012345\n", 19);
        probe(blob, size, pfc, length, PF_METADATA_VERSION);
    }
    free(pfc);
    free(blob);
}

static unsigned recipes(const char *dir, const char *name) {
    unsigned char cases[4096];
    unsigned char storage[1024], catalog[1024];
    unsigned char *blob = storage + 1;
    unsigned char *pfc = catalog + 1;
    size_t bytes = load(dir, name, ".txt", cases, sizeof(cases));
    cases[bytes] = 0;
    unsigned vectors = 0;
    for (char *line = strtok((char *)cases, "\n"); line; line = strtok(NULL, "\n")) {
        char label[80];
        unsigned expected, size, length;
        test = line;
        CHECK(sscanf(line, "%79s %u %u %u", label, &expected, &size, &length) == 4);
        CHECK(size < sizeof(storage) && length < sizeof(catalog));
        memset(storage, 0, sizeof(storage));
        memset(catalog, 0, sizeof(catalog));
        load(dir, "golden", ".pfm", blob, sizeof(storage) - 1);
        load(dir, "golden", ".pfc", pfc, sizeof(catalog) - 1);
        while ((line = strtok(NULL, "\n")) && strcmp(line, ".")) {
            char tag, hex[65];
            unsigned offset;
            CHECK(sscanf(line, "%c %u %64s", &tag, &offset, hex) == 3);
            CHECK(tag == 'c' || tag == 'p');
            unsigned char *buf = tag == 'p' ? blob : pfc;
            size_t limit = tag == 'p' ? size : length;
            size_t digits = strlen(hex);
            CHECK(digits % 2 == 0 && offset <= limit && digits / 2 <= limit - offset);
            for (size_t j = 0; j < digits; j += 2) {
                unsigned value;
                CHECK(sscanf(hex + j, "%2x", &value) == 1);
                buf[offset++] = (unsigned char)value;
            }
        }
        CHECK(line != NULL);
        probe(blob, size, pfc, length, expected);
        ++vectors;
    }
    return vectors;
}

int main(int argc, char **argv) {
    test = "fixture directory";
    CHECK(argc == 2);
    static const uint8_t empty_digest[] =
        "\xe3\xb0\xc4\x42\x98\xfc\x1c\x14\x9a\xfb\xf4\xc8\x99\x6f\xb9\x24"
        "\x27\xae\x41\xe4\x64\x9b\x93\x4c\xa4\x95\x99\x1b\x78\x52\xb8\x55";
    static const uint8_t abc_digest[] =
        "\xba\x78\x16\xbf\x8f\x01\xcf\xea\x41\x41\x40\xde\x5d\xae\x22\x23"
        "\xb0\x03\x61\xa3\x96\x17\x7a\x9c\xb4\x10\xff\x61\xf2\x00\x15\xad";
    test = "sha-empty";
    CHECK(pf_metadata_digest_matches((const uint8_t *)"", 0, empty_digest));
    test = "sha-abc";
    CHECK(pf_metadata_digest_matches((const uint8_t *)"abc", 3, abc_digest));
    test = "valid recipe file";
    unsigned vectors = recipes(argv[1], "valid");
    test = "malformed recipe file";
    vectors += recipes(argv[1], "malformed");
    test = "seeded fuzz";
    unsigned char blob[1024], pfc[1024];
    size_t size = load(argv[1], "golden", ".pfm", blob, sizeof(blob));
    size_t length = load(argv[1], "golden", ".pfc", pfc, sizeof(pfc));
    unsigned char statuses[1000];
    load_hex(argv[1], "fuzz", ".status", statuses, sizeof(statuses));
    uint32_t seed = 2608;
    for (unsigned i = 0; i < 4000; ++i) {
        seed = 1664525u * seed + 1013904223u;
        uint8_t bit = (uint8_t)(1u << (seed >> 29));
        blob[seed % size] ^= bit;
        probe(blob, size, pfc, length, (statuses[i / 4] >> (2 * (i % 4))) & 3);
        blob[seed % size] ^= bit;
    }
    test = "null arguments";
    CHECK(pf_metadata_open(NULL, blob, size, pfc, length) == PF_METADATA_INVALID);
    probe(NULL, 0, pfc, length, PF_METADATA_INVALID);
    probe(blob, size, NULL, 0, PF_METADATA_CATALOG_MISMATCH);
    test_bounds(argv[1], 65535);
    test_bounds(argv[1], 65536);
    printf("PFM1: %u vectors, 4000 seeded parity iterations, %u checks\n", vectors, checks);
    return 0;
}
