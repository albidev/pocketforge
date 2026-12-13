#include "pf_emulator_meta.h"
#include <string.h>

static pf_emulator_status fail(pf_emu_meta *meta, pf_emulator_status status)
{
    memset(meta, 0, sizeof *meta);
    return status;
}

static int eq(const char *p, size_t n, const char *s)
{
    return strlen(s) == n && memcmp(p, s, n) == 0;
}

static int id_char(char c, int first)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           (!first && (c == '.' || c == '_' || c == '-'));
}

static pf_emulator_status split(char *p, size_t n, char **fields, size_t expected)
{
    size_t count = 0;
    fields[count++] = p;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '\t') {
            p[i] = '\0';
            if (count == expected) return PF_EMULATOR_CORRUPT;
            fields[count++] = p + i + 1;
        }
    }
    return count == expected ? PF_EMULATOR_OK : PF_EMULATOR_CORRUPT;
}

static pf_emulator_status list(char *text, int resources, pf_emu_meta_row *row)
{
    if (!text[0]) return PF_EMULATOR_CORRUPT;
    char *item = text;
    while (1) {
        char *end = strchr(item, ',');
        size_t n = end ? (size_t)(end - item) : strlen(item);
        if (!n) return PF_EMULATOR_CORRUPT;
        if (resources) {
            unsigned bit;
            if (eq(item, n, "display")) bit = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY);
            else if (eq(item, n, "input")) bit = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT);
            else if (eq(item, n, "audio")) bit = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_AUDIO);
            else return PF_EMULATOR_CORRUPT;
            if (row->resources & bit) return PF_EMULATOR_CORRUPT;
            row->resources |= bit;
        } else {
            if (row->extension_count == PF_EMU_MAX_EXTENSIONS || n > PF_EMU_MAX_EXTENSION)
                return PF_EMULATOR_LIMIT;
            for (size_t i = 0; i < n; i++) {
                if (!((item[i] >= 'a' && item[i] <= 'z') ||
                      (item[i] >= '0' && item[i] <= '9'))) return PF_EMULATOR_CORRUPT;
            }
            for (size_t i = 0; i < row->extension_count; i++)
                if (strlen(row->extensions[i]) == n && !memcmp(row->extensions[i], item, n))
                    return PF_EMULATOR_CORRUPT;
            memcpy(row->extensions[row->extension_count++], item, n);
        }
        if (!end) break;
        item = end + 1;
    }
    return PF_EMULATOR_OK;
}

pf_emulator_status pf_emu_meta_parse(pf_emu_meta *meta, const char *bytes, size_t size)
{
    if (!meta) return PF_EMULATOR_INVALID;
    memset(meta, 0, sizeof *meta);
    if (!bytes) return fail(meta, PF_EMULATOR_INVALID);
    if (size > PF_EMU_META_MAX_FILE) return fail(meta, PF_EMULATOR_LIMIT);
    if (!size) return fail(meta, PF_EMULATOR_CORRUPT);

    /* Dispatch canonical future versions before interpreting the v1 body. */
    size_t line = 0;
    while (line < size && bytes[line] != '\n') line++;
    if (line == size) return fail(meta, PF_EMULATOR_CORRUPT);
    if (line >= 6 && memcmp(bytes, "PFER ", 5) == 0) {
        size_t digits = line - 5;
        if (digits && bytes[5] >= '1' && bytes[5] <= '9') {
            size_t i;
            for (i = 5; i < line; i++) if (bytes[i] < '0' || bytes[i] > '9') break;
            if (i == line && !(digits == 1 && bytes[5] == '1'))
                return fail(meta, PF_EMULATOR_UNSUPPORTED);
        }
    }
    if (line != 6 || memcmp(bytes, "PFER 1\n", 7) != 0)
        return fail(meta, PF_EMULATOR_CORRUPT);
    for (size_t i = 0; i < size; i++) {
        unsigned char c = (unsigned char)bytes[i];
        if (c >= 0x80 || c == 0 || c == '\r' || (c < 0x20 && c != '\t' && c != '\n'))
            return fail(meta, PF_EMULATOR_CORRUPT);
    }
    if (bytes[size - 1] != '\n') return fail(meta, PF_EMULATOR_CORRUPT);
    for (size_t i = 7; i < size; i++)
        if (bytes[i] == '\n' && (i == 7 || bytes[i - 1] == '\n'))
            return fail(meta, PF_EMULATOR_CORRUPT);

    memcpy(meta->parse_bytes, bytes, size);
    meta->parse_bytes[size] = '\0';
    size_t pos = 7;
    while (pos < size) {
        size_t end = pos;
        while (end < size && bytes[end] != '\n') end++;
        if (meta->count == PF_EMU_META_MAX_ROWS) return fail(meta, PF_EMULATOR_LIMIT);
        size_t n = end - pos;
        char *rowbuf = meta->parse_bytes + pos;
        rowbuf[n] = '\0';
        char *f[8];
        if (split(rowbuf, n, f, 8) != PF_EMULATOR_OK) return fail(meta, PF_EMULATOR_CORRUPT);
        pf_emu_meta_row row; memset(&row, 0, sizeof row);
        int found = 0;
        for (uint32_t s = 0; s < PF_CATALOG_SYSTEM_COUNT; s++) {
            const char *key = pf_catalog_system_key(s);
            if (eq(f[0], strlen(f[0]), key)) { row.system = s; found = 1; break; }
        }
        if (!found) return fail(meta, PF_EMULATOR_UNKNOWN_SYSTEM);
        size_t idn = strlen(f[1]);
        if (!idn || idn > PF_EMU_MAX_ID) {
            pf_emulator_status id_status = idn > PF_EMU_MAX_ID
                ? PF_EMULATOR_LIMIT : PF_EMULATOR_CORRUPT;
            return fail(meta, id_status);
        }
        for (size_t i = 0; i < idn; i++) {
            if (!id_char(f[1][i], i == 0)) return fail(meta, PF_EMULATOR_CORRUPT);
        }
        for (size_t i = 0; i < meta->count; i++)
            if (meta->rows[i].system == row.system || strcmp(meta->rows[i].id, f[1]) == 0)
                return fail(meta, PF_EMULATOR_DUPLICATE);
        memcpy(row.id, f[1], idn + 1);
        if (eq(f[2], strlen(f[2]), "host")) row.abi = PF_EMU_ABI_HOST;
        else if (eq(f[2], strlen(f[2]), "mipsel-o32-hf")) row.abi = PF_EMU_ABI_MIPSEL_O32_HF;
        else if (eq(f[2], strlen(f[2]), "unknown")) row.abi = PF_EMU_ABI_UNKNOWN;
        else return fail(meta, PF_EMULATOR_CORRUPT);
        if (eq(f[3], strlen(f[3]), "configured")) row.source = PF_EMU_SOURCE_CONFIGURED;
        else if (eq(f[3], strlen(f[3]), "stock")) row.source = PF_EMU_SOURCE_STOCK;
        else return fail(meta, PF_EMULATOR_CORRUPT);
        if (eq(f[4], strlen(f[4]), "0")) row.stock_load_verified = 0;
        else if (eq(f[4], strlen(f[4]), "1")) row.stock_load_verified = 1;
        else return fail(meta, PF_EMULATOR_CORRUPT);
        if (row.source != PF_EMU_SOURCE_STOCK && row.stock_load_verified)
            return fail(meta, PF_EMULATOR_CORRUPT);
        pf_emulator_status st = list(f[5], 1, &row);
        if (st != PF_EMULATOR_OK) return fail(meta, st);
        if (!f[6][0] || (f[6][0] == '0' && f[6][1])) return fail(meta, PF_EMULATOR_CORRUPT);
        unsigned priority = 0;
        for (size_t i = 0; f[6][i]; i++) {
            if (f[6][i] < '0' || f[6][i] > '9') return fail(meta, PF_EMULATOR_CORRUPT);
            unsigned digit = (unsigned)(f[6][i] - '0');
            if (priority > (PF_EMU_MAX_PRIORITY - digit) / 10u)
                return fail(meta, PF_EMULATOR_LIMIT);
            priority = priority * 10u + digit;
        }
        row.priority = priority;
        if (!strcmp(f[7], "*")) row.extension_count = 0;
        else {
            st = list(f[7], 0, &row);
            if (st != PF_EMULATOR_OK) return fail(meta, st);
            if (!row.extension_count) return fail(meta, PF_EMULATOR_CORRUPT);
        }
        meta->rows[meta->count++] = row;
        pos = end + 1;
    }
    return PF_EMULATOR_OK;
}
