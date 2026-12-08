#include "pf_metadata.h"
#include "metadata_digest.h"

#include <string.h>

/* SHA-256 compression on unaligned bytes. All additions use unsigned 32-bit words. */
static const uint32_t constants[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static uint32_t rotate(uint32_t x, unsigned shift) {
    return (x >> shift) | (x << (32 - shift));
}

static uint32_t big32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void compress(uint32_t state[8], const uint8_t block[64]) {
    uint32_t w[64];
    for (unsigned i = 0; i < 16; ++i) {
        w[i] = big32(block + 4 * i);
    }
    for (unsigned i = 16; i < 64; ++i) {
        uint32_t x = w[i - 15];
        uint32_t y = w[i - 2];
        uint32_t s0 = rotate(x, 7) ^ rotate(x, 18) ^ (x >> 3);
        uint32_t s1 = rotate(y, 17) ^ rotate(y, 19) ^ (y >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (unsigned i = 0; i < 64; ++i) {
        uint32_t s1 = rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25);
        uint32_t t1 = h + s1 + ((e & f) ^ (~e & g)) + constants[i] + w[i];
        uint32_t s0 = rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22);
        uint32_t t2 = s0 + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

int pf_metadata_digest_matches(const uint8_t *p, size_t size, const uint8_t *digest) {
    uint32_t state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint64_t bits = (uint64_t)size * 8;
    while (size >= 64) {
        compress(state, p);
        size -= 64;
        p += 64;
    }
    uint8_t tail[64] = {0};
    memcpy(tail, p, size);
    tail[size] = 0x80;
    if (size >= 56) {
        compress(state, tail);
        memset(tail, 0, sizeof(tail));
    }
    for (unsigned i = 0; i < 8; ++i) {
        tail[63 - i] = (uint8_t)(bits >> (8 * i));
    }
    compress(state, tail);
    for (unsigned i = 0; i < 8; ++i) {
        if (state[i] != big32(digest + i * 4)) {
            return 0;
        }
    }
    return 1;
}

enum { HEADER = 41, ROW = 29, LANG = 2, PARENT = 25, DEPTH = 27 };

static uint16_t little16(const uint8_t *p) {
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t little32(const uint8_t *p) {
    return little16(p) | (uint32_t)little16(p + 2) << 16;
}

static const uint8_t *record(const uint8_t *p, uint32_t index) {
    return p + HEADER + index * ROW;
}

static pf_metadata_status version(const uint8_t *data, size_t size) {
    if (!data || size < 5 || memcmp(data, "PFM", 3) || data[3] < '1' || data[3] > '9') {
        return PF_METADATA_INVALID;
    }
    size_t end = 4;
    while (end < size && data[end] >= '0' && data[end] <= '9') {
        ++end;
    }
    if (end == size || data[end] != '\n') {
        return PF_METADATA_INVALID;
    }
    return end == 4 && data[3] == '1' ? PF_METADATA_OK : PF_METADATA_VERSION;
}

static int bound(const uint8_t *cat, size_t size, uint32_t count, const uint8_t *digest) {
    if (!cat || size < 16 || size > 0x7fffffffu || memcmp(cat, "PFC1", 4)) {
        return 0;
    }
    uint32_t pool = 16 + 16 * count;
    return little32(cat + 4) == count && little32(cat + 8) == pool && pool <= size &&
           little32(cat + 12) == size - pool && pf_metadata_digest_matches(cat, size, digest);
}

static int arcade(const uint8_t *catalog, uint32_t index) {
    return little32(catalog + 16 + 16 * index) == 0;
}

static int valid_row(const uint8_t *data, uint32_t count, const uint8_t *cat, uint32_t i) {
    const uint8_t *r = record(data, i);
    unsigned flags = r[0];
    int languages = 0;
    for (unsigned j = 0; j < PF_METADATA_LANGUAGE_BYTES; ++j) {
        languages |= r[LANG + j];
    }
    if (flags > 31 || r[1] > 63 ||
        !!(flags & PF_METADATA_UNKNOWN_REGION) != !r[1] ||
        !!(flags & PF_METADATA_UNKNOWN_LANGUAGE) != !languages) {
        return 0;
    }
    unsigned parent = little16(r + PARENT);
    unsigned depth = little16(r + DEPTH);
    int clone = !!(flags & PF_METADATA_CLONE);
    int missing = parent == PF_METADATA_NO_PARENT;
    if (!!(flags & PF_METADATA_DANGLING) != (clone && missing) || (clone && !arcade(cat, i))) {
        return 0;
    }
    if (missing) {
        return depth == 0;
    }
    return clone && parent < count && arcade(cat, parent) &&
           depth == 1u + little16(record(data, parent) + DEPTH);
}

pf_metadata_status pf_metadata_open(pf_metadata *view, const void *data, size_t size,
                                    const void *catalog, size_t catalog_size) {
    const uint8_t *p = data;
    if (!view) {
        return PF_METADATA_INVALID;
    }
    *view = (pf_metadata){0};
    pf_metadata_status status = version(p, size);
    if (status != PF_METADATA_OK) {
        return status;
    }
    if (size < HEADER) {
        return PF_METADATA_INVALID;
    }
    uint32_t count = little32(p + 5);
    if (count > PF_METADATA_MAX_GAMES || size != HEADER + count * ROW) {
        return PF_METADATA_INVALID;
    }
    if (!bound(catalog, catalog_size, count, p + 9)) {
        return PF_METADATA_CATALOG_MISMATCH;
    }
    for (uint32_t i = 0; i < count; ++i) {
        if (!valid_row(p, count, catalog, i)) {
            return PF_METADATA_INVALID;
        }
    }
    view->data = p;
    view->count = count;
    return PF_METADATA_OK;
}

int pf_metadata_get(const pf_metadata *view, uint32_t index, pf_metadata_entry *entry) {
    if (!view || !entry || index >= view->count) {
        return 0;
    }
    const uint8_t *r = record(view->data, index);
    entry->flags = r[0];
    entry->regions = r[1];
    memcpy(entry->languages, r + LANG, PF_METADATA_LANGUAGE_BYTES);
    entry->parent = little16(r + PARENT);
    return 1;
}
