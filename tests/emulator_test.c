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
    CHECK(plan.argc == 0 && plan.argv[0] == NULL && plan.cwd[0] == 0);
}

static void test_bad_rows(void)
{
    const char *bad[] = {
        "nes\t../e\t\t{rom}\n", "nes\te\tbad//core\t{rom}\n", "nes\te\t\t\t{rom}\n",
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
    test_arguments();
    printf("emulator: %u checks passed\n", checks);
    return 0;
}
