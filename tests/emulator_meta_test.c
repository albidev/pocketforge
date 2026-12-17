#include "pf_catalog.h"
#include "pf_emulator_meta.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int b64_value(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static size_t decode64(const char *text, char *out)
{
    size_t input = strlen(text), output = 0;
    if (input % 4) return (size_t)-1;
    for (size_t i = 0; i < input; i += 4) {
        int a = b64_value(text[i]), b = b64_value(text[i + 1]);
        int c = text[i + 2] == '=' ? 0 : b64_value(text[i + 2]);
        int d = text[i + 3] == '=' ? 0 : b64_value(text[i + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0) return (size_t)-1;
        unsigned value = ((unsigned)a << 18) | ((unsigned)b << 12) |
                         ((unsigned)c << 6) | (unsigned)d;
        out[output++] = (char)(value >> 16);
        if (text[i + 2] != '=') out[output++] = (char)(value >> 8);
        if (text[i + 3] != '=') out[output++] = (char)value;
    }
    return output;
}

static int status_code(const char *name)
{
    static const char *names[] = {"OK", "CORRUPT", "UNSUPPORTED", "NO_ADAPTER", "INVALID",
                                  "LIMIT", "UNKNOWN_SYSTEM", "DUPLICATE", "IO"};
    for (int i = 0; i < 9; i++) if (!strcmp(names[i], name)) return i;
    return -1;
}

static char decoded[8192];

static size_t append_row(size_t used, const char *system, const char *id)
{
    int n = snprintf(decoded + used, sizeof decoded - used,
                    "%s%c%s%c%s%c%s%c0%c%s%c0%c*%c", system, 9, id, 9, "host", 9,
                    "configured", 9, 9, "display", 9, 9, 10);
    return n > 0 ? used + (size_t)n : (size_t)-1;
}

static size_t expand_vector(const char *text)
{
    if (text[0] != '@') return decode64(text, decoded);
    memcpy(decoded, "PFER 1", 6);
    decoded[6] = 10;
    size_t used = 7;
    if (!strcmp(text, "@DUPLICATE")) {
        used = append_row(used, "gb", "x");
        return append_row(used, "gb", "y");
    }
    if (!strncmp(text, "@ID", 3)) {
        unsigned length = (unsigned)atoi(text + 3);
        char id[34];
        memset(id, 'a', length);
        id[length] = 0;
        return append_row(used, "gb", id);
    }
    if (!strncmp(text, "@SIZE", 5)) {
        size_t size = (size_t)atoi(text + 5);
        used = append_row(used, "gb", "x");
        memset(decoded + used, ' ', size - used);
        return size;
    }
    if (!strncmp(text, "@ROWS", 5)) {
        unsigned rows = (unsigned)atoi(text + 5);
        unsigned count = rows == 15 ? 14u : rows;
        for (unsigned i = 0; i < count; i++) {
            char id[16];
            (void)snprintf(id, sizeof id, "emu-%u", i);
            used = append_row(used, pf_catalog_system_key(i), id);
        }
        if (rows == 15) used = append_row(used, "gb", "emu-14");
        return used;
    }
    return (size_t)-1;
}
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *f = fopen(argv[1], "r");
    if (!f) return 2;
    char line[8192]; unsigned count = 0;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, 9);
        if (!tab) return 1;
        *tab = '\0';
        int expected = status_code(line);
        size_t encoded = strlen(tab + 1);
        if (encoded) (tab + 1)[encoded - 1] = 0;
        if (expected < 0 || encoded > sizeof line - 1u) return 1;
        size_t size = strcmp(tab + 1, "-") == 0 ? 0 : expand_vector(tab + 1);
        if (size == (size_t)-1) return 1;
        pf_emu_meta *meta = calloc(1, sizeof *meta);
        if (!meta) return 1;
        pf_emulator_status got = pf_emu_meta_parse(meta, decoded, size);
        if ((int)got != expected || (got != PF_EMULATOR_OK && meta->count != 0)) {
            fprintf(stderr, "vector %u expected %s got %d\n", count + 1, line, (int)got);
            return 1;
        }
        count++; free(meta);
    }
    fclose(f);
    if (count < 45) return 1;
    printf("PFER vectors verified: %u\n", count);
    return 0;
}
