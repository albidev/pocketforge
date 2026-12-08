#define _FILE_OFFSET_BITS 64
#include "pf_emulator.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
static pf_emulator_map map;
static pf_emulator_plan plan;
static char fixture[4097];

#define CHECK(expr) do { \
    checks++; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d %s\n", __func__, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

static pf_emulator_span span(const char *text)
{
    return (pf_emulator_span){text, strlen(text)};
}

static pf_emulator_status build(unsigned system, const char *relative)
{
    return pf_emulator_build(&map, system, span("/emu"), span("/"), span(relative), &plan);
}

static void check_plan_cleared(void)
{
    CHECK(plan.argc == 0 && !plan.argv[0] && !plan.cwd[0]);
    for (size_t i = 0; i < PF_EMULATOR_MAX_ARGC + 1; i++) {
        CHECK(plan.argv[i] == NULL);
    }
    static const char empty_storage[sizeof(plan.storage)] = {0};
    static const char empty_cwd[sizeof(plan.cwd)] = {0};
    CHECK(memcmp(plan.storage, empty_storage, sizeof(plan.storage)) == 0);
    CHECK(memcmp(plan.cwd, empty_cwd, sizeof(plan.cwd)) == 0);
}

static void test_example(void)
{
    const char *expected[] = {
        "/emu/bin/test frontend", "--core", "/emu/cores/test.so", "/庭/game", "/庭/game",
        " '$()`*;雪\" ", "pre{rom}"
    };
    const pf_emulator_entry *entry;
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(pf_emulator_lookup(&map, PF_SYSTEM_NES, &entry) == PF_EMULATOR_OK);
    CHECK(entry->count == 6);
    CHECK(build(PF_SYSTEM_NES, "庭/game") == PF_EMULATOR_OK);
    CHECK(plan.argc == sizeof(expected) / sizeof(*expected));
    CHECK(strcmp(plan.cwd, "/emu") == 0);
    for (size_t i = 0; i < plan.argc; i++) {
        CHECK(strcmp(plan.argv[i], expected[i]) == 0);
    }
    CHECK(plan.argv[plan.argc] == NULL);
    CHECK(build(PF_SYSTEM_GB, "game") == PF_EMULATOR_OK);
    CHECK(plan.argc == 2);
    CHECK(plan.argv[2] == NULL);
    CHECK(strcmp(plan.argv[0], "/emu/bin/standalone") == 0);
    CHECK(build(PF_SYSTEM_ATARI, "game") == PF_EMULATOR_NO_ADAPTER);
    check_plan_cleared();
}

static void test_bad_rows(void)
{
    const char *bad[] = {
        "nes\t../e\t\t{rom}\n", "nes\te\tbad//core\t{rom}\n", "nes\te\t\t\t{rom}\n",
        "nes\te\tbad//core\t{rom}\t{core}\n",
        "nes\te\t\t{rom}\t\n", "nes\te\t\t{core}\t{rom}\n", "nes\te\tc\t{rom}\n",
        "nes\te\t\tpre{rom}\n", "nes\te\t\t{rom}", "nes\te\t\t{rom}\r\n",
        "nes\te\t\t{rom}\t\xc0\xaf\n", "\n"
    };
    const char *first[] = {"PFEM 1\n", "PFEM 1\ngb\te\t\t{rom}\n"};
    char buf[128];
    for (size_t i = 0; i < sizeof(first) / sizeof(*first); i++) {
        for (size_t j = 0; j < sizeof(bad) / sizeof(*bad); j++) {
            int length = snprintf(buf, sizeof(buf), "%s%s", first[i], bad[j]);
            CHECK(pf_emulator_parse(&map, buf, (size_t)length) == PF_EMULATOR_CORRUPT);
            CHECK(build(PF_SYSTEM_GB, "game") == PF_EMULATOR_NO_ADAPTER);
        }
    }
}

static void check_map_cleared(void)
{
    for (size_t i = 0; i < PF_CATALOG_SYSTEM_COUNT; i++) {
        const pf_emulator_entry *entry = &map.entries[i];
        CHECK(entry->count == 0);
        CHECK(entry->executable.data == NULL && entry->executable.length == 0);
        CHECK(entry->core.data == NULL && entry->core.length == 0);
        for (size_t j = 0; j < PF_EMULATOR_MAX_ARGC - 1; j++) {
            CHECK(entry->args[j].data == NULL && entry->args[j].length == 0);
        }
    }
}

static void test_late_row_failure(void)
{
    const char rows[] = "PFEM 1\ngb\te\t\t{rom}\nnes\temu\tc\t{core}\t{rom}\nsnes\te\t\tbad\n";
    CHECK(pf_emulator_parse(&map, rows, sizeof(rows) - 1) == PF_EMULATOR_CORRUPT);
    check_map_cleared();
}

static void test_corrupt_header_after_success(void)
{
    const char bad_header[] = "PFEM 1 \n";
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(map.entries[PF_SYSTEM_GB].count > 0);
    CHECK(map.entries[PF_SYSTEM_NES].count > 0);
    CHECK(pf_emulator_parse(&map, bad_header, sizeof(bad_header) - 1) == PF_EMULATOR_CORRUPT);
    check_map_cleared();
}

static void test_future_version_after_success(void)
{
    const char future[] = "PFEM 2\n";
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(map.entries[PF_SYSTEM_GB].count > 0);
    CHECK(map.entries[PF_SYSTEM_NES].count > 0);
    CHECK(pf_emulator_parse(&map, future, sizeof(future) - 1) == PF_EMULATOR_UNSUPPORTED);
    check_map_cleared();
}

static void test_relative_root_after_success(void)
{
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(build(PF_SYSTEM_GB, "game") == PF_EMULATOR_OK);
    CHECK(plan.argc == 2);
    CHECK(pf_emulator_build(&map, PF_SYSTEM_GB, span("emu"), span("/"), span("game"), &plan)
          == PF_EMULATOR_INVALID);
    check_plan_cleared();
}

static void test_arguments(void)
{
    const pf_emulator_entry *entry = NULL;
    pf_emulator_span root = span("/e");
    pf_emulator_span rel = span("g");
    pf_emulator_span bad = {NULL, 1};
    CHECK(pf_emulator_parse(NULL, fixture, strlen(fixture)) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_parse(&map, NULL, 1) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(pf_emulator_lookup(NULL, 7, &entry) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_lookup(&map, 7, NULL) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_lookup(&map, 14, &entry) == PF_EMULATOR_UNKNOWN_SYSTEM);
    CHECK(entry == NULL);
    CHECK(pf_emulator_lookup(&map, 7, &entry) == PF_EMULATOR_OK);
    CHECK(pf_emulator_lookup(&map, 0, &entry) == PF_EMULATOR_NO_ADAPTER);
    CHECK(entry == NULL);
    CHECK(pf_emulator_build(NULL, 7, root, root, rel, &plan) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_build(&map, 7, root, root, rel, NULL) == PF_EMULATOR_INVALID);
    CHECK(build(14, "g") == PF_EMULATOR_UNKNOWN_SYSTEM);
    CHECK(pf_emulator_build(&map, 7, bad, root, rel, &plan) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_build(&map, 7, root, bad, rel, &plan) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_build(&map, 7, root, root, bad, &plan) == PF_EMULATOR_INVALID);
}

static void test_bounds(void)
{
    static char bytes[4097];
    char path[1024];
    memset(path, 'r', sizeof(path));
    pf_emulator_span max_path = {path, 1023};
    pf_emulator_span long_path = {path, sizeof(path)};
    pf_emulator_span root = span("/");
    CHECK(pf_emulator_parse(&map, fixture, strlen(fixture)) == PF_EMULATOR_OK);
    CHECK(pf_emulator_build(&map, 3, root, root, max_path, &plan) == PF_EMULATOR_OK);
    CHECK(pf_emulator_build(&map, 3, root, root, long_path, &plan) == PF_EMULATOR_INVALID);
    path[0] = '/';
    CHECK(pf_emulator_build(&map, 3, max_path, max_path, span("g"), &plan) == PF_EMULATOR_OK);
    CHECK(pf_emulator_build(&map, 3, long_path, root, span("g"), &plan) == PF_EMULATOR_INVALID);
    CHECK(pf_emulator_build(&map, 3, root, long_path, span("g"), &plan) == PF_EMULATOR_INVALID);
    path[1] = 0;
    CHECK(pf_emulator_build(&map, 3, max_path, root, span("g"), &plan) == PF_EMULATOR_INVALID);

    size_t used = 7;
    memcpy(bytes, "PFEM 1\n", used);
    for (unsigned i = 0; i < PF_CATALOG_SYSTEM_COUNT; i++) {
        int n = snprintf(bytes + used, sizeof(bytes) - used, "%s\te\t\t{rom}\n",
                         pf_catalog_system_key(i));
        CHECK(n > 0);
        used += (size_t)n;
    }
    CHECK(pf_emulator_parse(&map, bytes, used) == PF_EMULATOR_OK);
    memcpy(bytes + used, "gb\te\t\t{rom}\n", 12);
    CHECK(pf_emulator_parse(&map, bytes, used + 12) == PF_EMULATOR_DUPLICATE);

    const char prefix[] = "PFEM 1\nnes\te\t\t{rom}";
    used = sizeof(prefix) - 1;
    memcpy(bytes, prefix, used);
    for (int i = 0; i < 14; i++) {
        memcpy(bytes + used, "\tx", 2);
        used += 2;
    }
    bytes[used] = '\n';
    CHECK(pf_emulator_parse(&map, bytes, used + 1) == PF_EMULATOR_OK);
    CHECK(build(7, "g") == PF_EMULATOR_OK && plan.argc == 16 && !plan.argv[16]);
    memcpy(bytes + used, "\tx\n", 3);
    CHECK(pf_emulator_parse(&map, bytes, used + 3) == PF_EMULATOR_LIMIT);
    used = sizeof(prefix) - 1;
    bytes[used++] = '\t';
    memset(bytes + used, 'x', 255);
    used += 255;
    bytes[used] = '\n';
    CHECK(pf_emulator_parse(&map, bytes, used + 1) == PF_EMULATOR_OK);
    memcpy(bytes + used, "x\n", 2);
    CHECK(pf_emulator_parse(&map, bytes, used + 2) == PF_EMULATOR_LIMIT);

    const char *repeated = "PFEM 1\nnes\te\t\t{rom}\t{rom}\txx\n";
    CHECK(pf_emulator_parse(&map, repeated, strlen(repeated)) == PF_EMULATOR_OK);
    memset(path, 'r', sizeof(path));
    path[0] = '/';
    pf_emulator_span relative = {path + 1, 1019};
    CHECK(pf_emulator_build(&map, 7, span("/e"), max_path, relative, &plan) == PF_EMULATOR_OK);
    CHECK(strlen(plan.argv[1]) == 2043 && strlen(plan.argv[2]) == 2043);
    CHECK(plan.argv[3] + 3 == plan.storage + sizeof(plan.storage));
    CHECK(pf_emulator_build(&map, 7, span("/ee"), max_path, relative, &plan) == PF_EMULATOR_LIMIT);
    check_plan_cleared();

    /* Four rows of 1022 bytes plus the header, then extend the last row to fill the file. */
    used = 7;
    for (unsigned i = 0; i < 4; i++) {
        size_t end = used + 1022;
        const char *name = pf_catalog_system_key(i);
        memcpy(bytes + used, name, strlen(name));
        used += strlen(name);
        bytes[used++] = '\t';
        size_t padding = end - used - 8;
        memset(bytes + used, 'e', padding);
        used += padding;
        memcpy(bytes + used, "\t\t{rom}\n", 8);
        used += 8;
    }
    CHECK(used == 4095);
    /* Last row needs another token, so reclaim its last three executable bytes. */
    memcpy(bytes + used - 11, "\t\t{rom}\txxx\n", 12);
    CHECK(pf_emulator_parse(&map, bytes, 4096) == PF_EMULATOR_OK);
    memcpy(bytes + 4095, "x\n", 2);
    CHECK(pf_emulator_parse(&map, bytes, 4097) == PF_EMULATOR_LIMIT);
    memcpy(bytes, "PFEM 2\n", 7);
    CHECK(pf_emulator_parse(&map, bytes, 4097) == PF_EMULATOR_UNSUPPORTED);
}

static void test_error_precedence(void)
{
    const char split_version[] = "PFEM 2\r3\n";
    const char duplicate[] = "PFEM 1\nnes\te\t\t{rom}\nnes\t../e\t\t{rom}\n";
    static char oversized[PF_EMULATOR_MAX_FILE + 1];
    const char header[] = "\xef\xbb\xbfPFEM 1\n";
    memset(oversized, 'x', sizeof(oversized));
    memcpy(oversized, header, sizeof(header) - 1);
    CHECK(pf_emulator_parse(&map, split_version, strlen(split_version)) == PF_EMULATOR_CORRUPT);
    CHECK(pf_emulator_parse(&map, oversized, sizeof(oversized)) == PF_EMULATOR_LIMIT);
    CHECK(pf_emulator_parse(&map, duplicate, strlen(duplicate)) == PF_EMULATOR_DUPLICATE);
}

int main(int argc, char **argv)
{
    char path[1024];
    CHECK(argc == 2);
    int size = snprintf(path, sizeof(path), "%s/example.pfem", argv[1]);
    CHECK(size >= 0 && (size_t)size < sizeof(path));
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    size_t length = fread(fixture, 1, sizeof(fixture), file);
    CHECK(feof(file) && !ferror(file) && length < sizeof(fixture));
    CHECK(fclose(file) == 0);
    test_example();
    test_bad_rows();
    test_late_row_failure();
    test_corrupt_header_after_success();
    test_future_version_after_success();
    test_relative_root_after_success();
    test_arguments();
    test_bounds();
    test_error_precedence();
    printf("emulator: %u checks passed\n", checks);
    return 0;
}
