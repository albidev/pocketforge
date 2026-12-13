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

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *f = fopen(argv[1], "r");
    if (!f) return 2;
    char line[128]; unsigned count = 0;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, 9);
        if (!tab) return 1;
        *tab = '\0';
        int expected = status_code(line);
        size_t encoded = strlen(tab + 1);
        if (encoded) (tab + 1)[encoded - 1] = 0;
        if (expected < 0 || encoded > 100) return 1;
        char bytes[128];
        size_t size = strcmp(tab + 1, "-") == 0 ? 0 : decode64(tab + 1, bytes);
        if (size == (size_t)-1) return 1;
        pf_emu_meta *meta = calloc(1, sizeof *meta);
        if (!meta) return 1;
        pf_emulator_status got = pf_emu_meta_parse(meta, bytes, size);
        if ((int)got != expected || (got != PF_EMULATOR_OK && meta->count != 0)) {
            fprintf(stderr, "vector %u expected %s got %d\n", count + 1, line, (int)got);
            return 1;
        }
        count++; free(meta);
    }
    fclose(f);
    printf("PFER: %u vectors\n", count);
    return 0;
}
