/* Q30 portable Gaming Runtime tests: registry, save path derivation, game session lifecycle
 * over a scripted mock adapter and host. No file or process calls: runs on the host, under
 * sanitizers and cross-built under qemu-mipsel. */
#include "pf_game_session.h"
#include "pf_gaming_registry.h"
#include "pf_emulator_meta.h"
#include "pf_save.h"
#include "pf_process.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #test); \
        exit(1); \
    } \
} while (0)

enum { ARCADE = 0, GB = 3, GBA = 4, MEGADRIVE = 6, NES = 7, PCE = 9, SNES = 12 };

static pf_emulator_span span(const char *text)
{
    return (pf_emulator_span){text, strlen(text)};
}

static const char pfem_text[] =
    "PFEM 1\n"
    "gb\tbin/gb\t\t{rom}\n"
    "nes\tbin/frontend\tcores/nes.so\t--core\t{core}\t{rom}\n"
    "snes\tbin/snes\t\t-f\t{rom}\n";
static pf_emulator_map pfem;
static const char pfem_rep_text[] = "PFEM 1\npce\tbin/pce\t\t{rom}\t{rom}\t{rom}\n";
static pf_emulator_map pfem_rep;

static void load_map(void)
{
    CHECK(pf_emulator_parse(&pfem, pfem_text, sizeof pfem_text - 1u) == PF_EMULATOR_OK);
}

/* ---- scripted probe ---- */
typedef struct {
    pf_emu_probe_result executable;
    pf_emu_probe_result core;
    unsigned calls;
    unsigned core_calls;
    pf_emu_registry *reenter;
    pf_emu_status reentry[3];
    char last_root[PF_EMULATOR_MAX_ROOT + 1u];
} probe_script;

static pf_emu_probe_result probe_file(void *context, pf_emu_role role, const char *root,
                                      pf_emulator_span relative)
{
    probe_script *p = context;
    CHECK(relative.data && relative.length);
    snprintf(p->last_root, sizeof p->last_root, "%s", root);
    p->calls++;
    if (p->reenter) {
        pf_emu_descriptor d = {0};
        pf_emu_selection sel;
        p->reentry[0] = pf_emu_registry_add(p->reenter, &d);
        p->reentry[1] = pf_emu_registry_discover(p->reenter, span("/x"), NULL);
        p->reentry[2] = pf_emu_select(p->reenter, GB, span("a.gb"), NULL, &sel);
    }
    if (role == PF_EMU_ROLE_CORE) {
        p->core_calls++;
        return p->core;
    }
    return p->executable;
}

static pf_emu_descriptor descriptor(const char *id, uint32_t system)
{
    pf_emu_descriptor d = {0};
    d.id = id;
    d.map = &pfem;
    d.system = system;
    d.abi = PF_EMU_ABI_HOST;
    d.source = PF_EMU_SOURCE_CONFIGURED;
    d.resources = PF_RUNTIME_RES_ALL;
    d.priority = PF_EMU_DEFAULT_PRIORITY;
    return d;
}

static pf_emu_registry registry;

static void test_registry_init(void)
{
    CHECK(pf_emu_registry_init(NULL, PF_EMU_ABI_HOST, 0) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_UNKNOWN, 0) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_COUNT, 0) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, 8u) == PF_EMU_INVALID);
    pf_emu_descriptor d = descriptor("gb", GB);
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID); /* unusable after INVALID */
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_MIPSEL_O32_HF, PF_RUNTIME_RES_ALL) ==
          PF_EMU_OK);
    CHECK(registry.count == 0 && registry.emulator_root[0] == '\0');
}

static void test_registry_add(void)
{
    load_map();
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    pf_emu_descriptor d = descriptor("gb", GB);
    CHECK(pf_emu_registry_add(NULL, &d) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_add(&registry, NULL) == PF_EMU_INVALID);
    /* ID grammar and the 32-byte N / N+1 bound. */
    const char *bad_ids[] = {"", "Gb", ".gb", "-gb", "g b", "g/b", "gb\n",
                             "abcdefghijklmnopqrstuvwxyz0123456"};
    for (size_t i = 0; i < sizeof bad_ids / sizeof *bad_ids; i++) {
        d.id = bad_ids[i];
        CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    }
    d.id = NULL;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("abcdefghijklmnopqrstuvwxyz012345", GB);
    CHECK(strlen(d.id) == PF_EMU_MAX_ID);
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    CHECK(registry.count == 1 && registry.records[0].state == PF_EMU_STATE_UNPROBED);
    CHECK(registry.records[0].entry == &pfem.entries[GB]);
    /* Field ranges. */
    d = descriptor("x", GB);
    d.abi = PF_EMU_ABI_COUNT;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", GB);
    d.source = PF_EMU_SOURCE_COUNT;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", GB);
    d.resources = 0;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d.resources = PF_RUNTIME_RES_ALL + 1u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", GB);
    d.priority = PF_EMU_MAX_PRIORITY + 1u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", GB);
    d.map = NULL;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", PF_CATALOG_SYSTEM_COUNT);
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d = descriptor("x", GBA); /* valid system without a PFEM row */
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_NO_ADAPTER);
    /* Extensions: grammar, 15-byte and 8-entry N / N+1 bounds, uniqueness. */
    const char *nine[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
    d = descriptor("x", GB);
    d.extensions = nine;
    d.extension_count = 9;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    d.extension_count = 0;
    d.extensions = NULL;
    d.extension_count = 1;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    const char *bad_ext[][1] = {{""}, {"GB"}, {".gb"}, {"g-b"}, {"abcdefghijklmnop"}};
    for (size_t i = 0; i < sizeof bad_ext / sizeof *bad_ext; i++) {
        d.extensions = bad_ext[i];
        d.extension_count = 1;
        CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    }
    const char *dup[] = {"gb", "gb"};
    d.extensions = dup;
    d.extension_count = 2;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_INVALID);
    CHECK(registry.count == 1);
    const char *max_ext[] = {"abcdefghijklmno"};
    d.extensions = max_ext;
    d.extension_count = 1;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("y", GB);
    d.extensions = nine;
    d.extension_count = 8;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    CHECK(registry.records[2].extension_count == 8);
    CHECK(strcmp(registry.records[2].extensions[7], "h") == 0);
    d = descriptor("y", NES);
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_DUPLICATE);
    CHECK(registry.count == 3);
    /* Capacity: the 32nd record fits, the 33rd is FULL. */
    char ids[PF_EMU_MAX_EMULATORS + 1u][8];
    for (size_t i = registry.count; i <= PF_EMU_MAX_EMULATORS; i++) {
        snprintf(ids[i], sizeof ids[i], "e%zu", i);
        d = descriptor(ids[i], NES);
        pf_emu_status expected = i < PF_EMU_MAX_EMULATORS ? PF_EMU_OK : PF_EMU_FULL;
        CHECK(pf_emu_registry_add(&registry, &d) == expected);
    }
    CHECK(registry.count == PF_EMU_MAX_EMULATORS);
}

static void test_registry_add_pfem(void)
{
    load_map();
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    CHECK(pf_emu_registry_add_pfem(&registry, NULL, PF_EMU_ABI_HOST, 1u) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_add_pfem(&registry, &pfem, PF_EMU_ABI_HOST, 0) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_add_pfem(&registry, &pfem, PF_EMU_ABI_COUNT, 1u) == PF_EMU_INVALID);
    pf_emu_descriptor d = descriptor("snes", SNES);
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    /* All-or-nothing: the "snes" collision rejects gb and nes too. */
    CHECK(pf_emu_registry_add_pfem(&registry, &pfem, PF_EMU_ABI_HOST, 1u) == PF_EMU_DUPLICATE);
    CHECK(registry.count == 1);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    char ids[PF_EMU_MAX_EMULATORS][8];
    for (size_t i = 0; i < PF_EMU_MAX_EMULATORS - 2u; i++) {
        snprintf(ids[i], sizeof ids[i], "f%zu", i);
        d = descriptor(ids[i], GB);
        CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    }
    CHECK(pf_emu_registry_add_pfem(&registry, &pfem, PF_EMU_ABI_HOST, 1u) == PF_EMU_FULL);
    CHECK(registry.count == PF_EMU_MAX_EMULATORS - 2u);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    for (size_t i = 0; i < PF_EMU_MAX_EMULATORS - 3u; i++) {
        d = descriptor(ids[i], GB);
        CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    }
    CHECK(pf_emu_registry_add_pfem(&registry, &pfem, PF_EMU_ABI_HOST, 5u) == PF_EMU_OK);
    CHECK(registry.count == PF_EMU_MAX_EMULATORS);
    const pf_emu_record *r = &registry.records[PF_EMU_MAX_EMULATORS - 3u];
    CHECK(strcmp(r[0].id, "gb") == 0 && strcmp(r[1].id, "nes") == 0 &&
          strcmp(r[2].id, "snes") == 0);
    CHECK(r[1].system == NES && r[1].resources == 5u && r[1].priority == PF_EMU_DEFAULT_PRIORITY);
    CHECK(r[1].source == PF_EMU_SOURCE_CONFIGURED && r[1].extension_count == 0);
}

static void test_registry_discover(void)
{
    load_map();
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_BIT(0) |
                                                         PF_RUNTIME_RES_BIT(1)) == PF_EMU_OK);
    pf_emu_descriptor d = descriptor("unknown", GB);
    d.abi = PF_EMU_ABI_UNKNOWN;
    d.source = PF_EMU_SOURCE_STOCK;
    d.resources = 1u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("mips", GB);
    d.abi = PF_EMU_ABI_MIPSEL_O32_HF;
    d.source = PF_EMU_SOURCE_STOCK;
    d.resources = 1u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("stock", GB);
    d.source = PF_EMU_SOURCE_STOCK;
    d.resources = 1u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("audio", GB); /* AUDIO is not available on this host */
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("verified", GB);
    d.source = PF_EMU_SOURCE_STOCK;
    d.stock_load_verified = 7;
    d.resources = 3u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    d = descriptor("core", NES);
    d.resources = 3u;
    CHECK(pf_emu_registry_add(&registry, &d) == PF_EMU_OK);
    probe_script p = {PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_REGULAR, 0, 0, NULL, {0}, {0}};
    pf_emu_probe probe = {probe_file, &p};
    /* Argument errors change nothing. */
    CHECK(pf_emu_registry_discover(NULL, span("/emu"), &probe) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_discover(&registry, span("emu"), &probe) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_discover(&registry, span("/emu/../x"), &probe) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_discover(&registry, span("/emu/"), &probe) == PF_EMU_INVALID);
    CHECK(pf_emu_registry_discover(&registry, span("/emu"), NULL) == PF_EMU_INVALID);
    pf_emu_probe empty = {NULL, NULL};
    CHECK(pf_emu_registry_discover(&registry, span("/emu"), &empty) == PF_EMU_INVALID);
    char root[PF_EMULATOR_MAX_ROOT + 2u];
    memset(root, 'r', sizeof root);
    root[0] = '/';
    CHECK(pf_emu_registry_discover(&registry, (pf_emulator_span){root, PF_EMULATOR_MAX_ROOT + 1u},
                                   &probe) == PF_EMU_INVALID);
    CHECK(p.calls == 0 && registry.emulator_root[0] == '\0');
    CHECK(registry.records[0].state == PF_EMU_STATE_UNPROBED);
    CHECK(pf_emu_registry_discover(&registry, (pf_emulator_span){root, PF_EMULATOR_MAX_ROOT},
                                   &probe) == PF_EMU_OK);
    CHECK(strlen(registry.emulator_root) == PF_EMULATOR_MAX_ROOT);
    /* Static checks never probe: only "verified" (1) and "core" (2) reach the probe. */
    CHECK(registry.records[0].state == PF_EMU_STATE_ABI_UNKNOWN);
    CHECK(registry.records[1].state == PF_EMU_STATE_ABI_MISMATCH);
    CHECK(registry.records[2].state == PF_EMU_STATE_UNVERIFIED_STOCK);
    CHECK(registry.records[3].state == PF_EMU_STATE_RESOURCES_UNAVAILABLE);
    CHECK(registry.records[4].state == PF_EMU_STATE_AVAILABLE);
    CHECK(registry.records[4].stock_load_verified == 1);
    CHECK(registry.records[5].state == PF_EMU_STATE_AVAILABLE);
    CHECK(p.calls == 3 && p.core_calls == 1);
    struct {
        pf_emu_probe_result executable, core;
        pf_emu_state gb, nes;
        unsigned core_calls;
    } cases[] = {
        {PF_EMU_PROBE_MISSING, PF_EMU_PROBE_REGULAR, PF_EMU_STATE_MISSING_EXECUTABLE,
         PF_EMU_STATE_MISSING_EXECUTABLE, 0},
        {PF_EMU_PROBE_NOT_REGULAR, PF_EMU_PROBE_REGULAR, PF_EMU_STATE_EXECUTABLE_NOT_REGULAR,
         PF_EMU_STATE_EXECUTABLE_NOT_REGULAR, 0},
        {PF_EMU_PROBE_NOT_EXECUTABLE, PF_EMU_PROBE_REGULAR,
         PF_EMU_STATE_EXECUTABLE_NOT_PERMITTED, PF_EMU_STATE_EXECUTABLE_NOT_PERMITTED, 0},
        {PF_EMU_PROBE_ERROR, PF_EMU_PROBE_REGULAR, PF_EMU_STATE_PROBE_ERROR,
         PF_EMU_STATE_PROBE_ERROR, 0},
        {(pf_emu_probe_result)99, PF_EMU_PROBE_REGULAR, PF_EMU_STATE_PROBE_ERROR,
         PF_EMU_STATE_PROBE_ERROR, 0},
        {PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_MISSING, PF_EMU_STATE_AVAILABLE,
         PF_EMU_STATE_MISSING_CORE, 1},
        {PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_NOT_REGULAR, PF_EMU_STATE_AVAILABLE,
         PF_EMU_STATE_CORE_NOT_REGULAR, 1},
        {PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_NOT_EXECUTABLE, PF_EMU_STATE_AVAILABLE,
         PF_EMU_STATE_PROBE_ERROR, 1},
        {PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_ERROR, PF_EMU_STATE_AVAILABLE,
         PF_EMU_STATE_PROBE_ERROR, 1},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        p = (probe_script){cases[i].executable, cases[i].core, 0, 0, NULL, {0}, {0}};
        CHECK(pf_emu_registry_discover(&registry, span("/"), &probe) == PF_EMU_OK);
        CHECK(registry.records[4].state == cases[i].gb);
        CHECK(registry.records[5].state == cases[i].nes);
        CHECK(p.core_calls == cases[i].core_calls);
        CHECK(strcmp(p.last_root, "/") == 0);
    }
    /* Probe callbacks cannot reenter the registry. */
    p = (probe_script){PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_REGULAR, 0, 0, &registry, {0}, {0}};
    CHECK(pf_emu_registry_discover(&registry, span("/emu"), &probe) == PF_EMU_OK);
    CHECK(p.reentry[0] == PF_EMU_REENTRANT && p.reentry[1] == PF_EMU_REENTRANT &&
          p.reentry[2] == PF_EMU_REENTRANT);
    CHECK(!registry.discovering && strcmp(registry.emulator_root, "/emu") == 0);
    p = (probe_script){PF_EMU_PROBE_REGULAR, PF_EMU_PROBE_REGULAR, 0, 0, NULL, {0}, {0}};
    CHECK(pf_emu_registry_discover(&registry,
          (pf_emulator_span){registry.emulator_root, strlen(registry.emulator_root)},
          &probe) == PF_EMU_OK);
    CHECK(strcmp(registry.emulator_root, "/emu") == 0);
    CHECK(registry.records[4].state == PF_EMU_STATE_AVAILABLE);
}

static void discover_all(pf_emu_registry *r, pf_emu_probe_result result)
{
    probe_script p = {result, PF_EMU_PROBE_REGULAR, 0, 0, NULL, {0}, {0}};
    pf_emu_probe probe = {probe_file, &p};
    CHECK(pf_emu_registry_discover(r, span("/emu"), &probe) == PF_EMU_OK);
}

static void test_accepts(void)
{
    pf_emu_record record = {0};
    CHECK(!pf_emu_accepts(NULL, span("a.nes")));
    CHECK(pf_emu_accepts(&record, span("anything")));
    record.extension_count = 2;
    memcpy(record.extensions[0], "nes", 4);
    memcpy(record.extensions[1], "fds", 4);
    CHECK(pf_emu_accepts(&record, span("a.nes")));
    CHECK(pf_emu_accepts(&record, span("dir/A.NeS")));
    CHECK(pf_emu_accepts(&record, span("a.b.fds")));
    CHECK(pf_emu_accepts(&record, span("x.y/z.nes")));
    CHECK(!pf_emu_accepts(&record, span(".nes")));
    CHECK(!pf_emu_accepts(&record, span("dir/.nes")));
    CHECK(!pf_emu_accepts(&record, span("dir.nes/game")));
    CHECK(!pf_emu_accepts(&record, span("game.")));
    CHECK(!pf_emu_accepts(&record, span("game.nesx")));
    CHECK(!pf_emu_accepts(&record, span("game.ne")));
    CHECK(pf_emu_accepts(&record, span("game")) == 0);
    CHECK(!pf_emu_accepts(&record, (pf_emulator_span){NULL, 3}));
    CHECK(!pf_emu_accepts(&record, (pf_emulator_span){NULL, 0}));
    record.extension_count = 0;
    CHECK(pf_emu_accepts(&record, (pf_emulator_span){NULL, 0}));
}

static void test_select(void)
{
    load_map();
    const char *nes_ext[] = {"nes"};
    const char *fds_ext[] = {"fds"};
    pf_emu_selection sel;
    for (int reverse = 0; reverse < 2; reverse++) {
        CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
        pf_emu_descriptor ds[4] = {descriptor("zeta", NES), descriptor("alpha", NES),
                                   descriptor("fast", NES), descriptor("disk", NES)};
        ds[2].priority = 10;
        ds[2].extensions = nes_ext;
        ds[2].extension_count = 1;
        ds[3].priority = 0;
        ds[3].extensions = fds_ext;
        ds[3].extension_count = 1;
        for (size_t i = 0; i < 4; i++) {
            CHECK(pf_emu_registry_add(&registry, &ds[reverse ? 3 - i : i]) == PF_EMU_OK);
        }
        discover_all(&registry, PF_EMU_PROBE_REGULAR);
        /* Format filter, then priority. */
        CHECK(pf_emu_select(&registry, NES, span("games/mario.nes"), NULL, &sel) == PF_EMU_OK);
        CHECK(sel.status == PF_EMU_OK && strcmp(sel.record->id, "fast") == 0);
        CHECK(sel.candidates == 4 && sel.format_matches == 3 && !sel.blocker);
        CHECK(pf_emu_select(&registry, NES, span("zelda.FDS"), NULL, &sel) == PF_EMU_OK);
        CHECK(strcmp(sel.record->id, "disk") == 0);
        /* Equal priority: bytewise-smallest ID regardless of insertion order. */
        CHECK(pf_emu_select(&registry, NES, span("rom.unf"), NULL, &sel) == PF_EMU_OK);
        CHECK(strcmp(sel.record->id, "alpha") == 0 && sel.format_matches == 2);
        /* Explicit selection never falls back. */
        CHECK(pf_emu_select(&registry, NES, span("a.nes"), "zeta", &sel) == PF_EMU_OK);
        CHECK(strcmp(sel.record->id, "zeta") == 0);
        CHECK(pf_emu_select(&registry, NES, span("a.nes"), "disk", &sel) ==
              PF_EMU_UNSUPPORTED_FORMAT);
        CHECK(!sel.record && !sel.blocker);
        CHECK(pf_emu_select(&registry, NES, span("a.nes"), "nope", &sel) == PF_EMU_NOT_FOUND);
        CHECK(pf_emu_select(&registry, GB, span("a.gb"), "zeta", &sel) == PF_EMU_WRONG_SYSTEM);
        CHECK(pf_emu_select(&registry, NES, span("a.nes"), "Bad", &sel) == PF_EMU_INVALID);
        CHECK(pf_emu_select(&registry, GB, span("a.gb"), NULL, &sel) == PF_EMU_NO_EMULATOR);
        CHECK(sel.candidates == 0);
        CHECK(pf_emu_select(&registry, NES, span("a.fds"), NULL, &sel) == PF_EMU_OK);
    }
    /* Unavailable records are skipped; the preferred blocked record is reported. */
    registry.records[0].state = PF_EMU_STATE_MISSING_EXECUTABLE; /* never written by callers;
                                                                    simulated discovery */
    for (size_t i = 0; i < registry.count; i++) {
        if (strcmp(registry.records[i].id, "fast") == 0) {
            registry.records[i].state = PF_EMU_STATE_MISSING_CORE;
        }
    }
    CHECK(pf_emu_select(&registry, NES, span("a.nes"), NULL, &sel) == PF_EMU_OK);
    CHECK(strcmp(sel.record->id, "alpha") == 0 || strcmp(sel.record->id, "zeta") == 0);
    CHECK(!sel.blocker);
    CHECK(pf_emu_select(&registry, NES, span("a.nes"), "fast", &sel) == PF_EMU_UNAVAILABLE);
    CHECK(!sel.record && strcmp(sel.blocker->id, "fast") == 0);
    discover_all(&registry, PF_EMU_PROBE_MISSING);
    CHECK(pf_emu_select(&registry, NES, span("a.nes"), NULL, &sel) == PF_EMU_NONE_AVAILABLE);
    CHECK(!sel.record && strcmp(sel.blocker->id, "fast") == 0 && sel.format_matches == 3);
    CHECK(pf_emu_select(&registry, NES, span("a.zip"), NULL, &sel) == PF_EMU_NONE_AVAILABLE);
    CHECK(strcmp(sel.blocker->id, "alpha") == 0);
    /* Format filter excludes every candidate. */
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    pf_emu_descriptor only = descriptor("only", NES);
    only.extensions = nes_ext;
    only.extension_count = 1;
    CHECK(pf_emu_registry_add(&registry, &only) == PF_EMU_OK);
    discover_all(&registry, PF_EMU_PROBE_REGULAR);
    CHECK(pf_emu_select(&registry, NES, span("a.zip"), NULL, &sel) == PF_EMU_UNSUPPORTED_FORMAT);
    CHECK(sel.candidates == 1 && sel.format_matches == 0);
    /* UNPROBED records are not selectable. */
    CHECK(pf_emu_registry_add(&registry, &(pf_emu_descriptor){
        .id = "late", .map = &pfem, .system = NES, .abi = PF_EMU_ABI_HOST,
        .resources = 1u, .priority = 0}) == PF_EMU_OK);
    CHECK(pf_emu_select(&registry, NES, span("a.nes"), NULL, &sel) == PF_EMU_OK);
    CHECK(strcmp(sel.record->id, "only") == 0);
    /* Argument errors. */
    CHECK(pf_emu_select(&registry, NES, span("a.nes"), NULL, NULL) == PF_EMU_INVALID);
    CHECK(pf_emu_select(NULL, NES, span("a.nes"), NULL, &sel) == PF_EMU_INVALID);
    CHECK(pf_emu_select(&registry, PF_CATALOG_SYSTEM_COUNT, span("a.nes"), NULL, &sel) ==
          PF_EMU_INVALID);
    const char *bad_paths[] = {"", "/a.nes", "../a.nes", "a/./b.nes", "a\\b.nes", "a:b.nes",
                               "dir/"};
    for (size_t i = 0; i < sizeof bad_paths / sizeof *bad_paths; i++) {
        CHECK(pf_emu_select(&registry, NES, span(bad_paths[i]), NULL, &sel) == PF_EMU_INVALID);
        CHECK(sel.status == PF_EMU_INVALID && !sel.record && !sel.blocker);
    }
}

static void test_names(void)
{
    CHECK(strcmp(pf_emu_status_name(PF_EMU_OK), "OK") == 0);
    CHECK(strcmp(pf_emu_status_name(PF_EMU_REENTRANT), "REENTRANT") == 0);
    CHECK(strcmp(pf_emu_status_name(PF_EMU_STATUS_COUNT), "INVALID") == 0);
    CHECK(strcmp(pf_emu_state_name(PF_EMU_STATE_PROBE_ERROR), "PROBE_ERROR") == 0);
    CHECK(strcmp(pf_emu_state_name(PF_EMU_STATE_COUNT), "INVALID") == 0);
    CHECK(strcmp(pf_save_status_name(PF_SAVE_IO), "IO") == 0);
    CHECK(strcmp(pf_save_status_name(PF_SAVE_STATUS_COUNT), "INVALID") == 0);
    CHECK(strcmp(pf_game_status_name(PF_GAME_RELEASE_FAILED), "RELEASE_FAILED") == 0);
    CHECK(strcmp(pf_game_status_name(PF_GAME_STATUS_COUNT), "INVALID") == 0);
    CHECK(strcmp(pf_game_state_name(PF_GAME_FINISHED), "FINISHED") == 0);
    CHECK(strcmp(pf_game_state_name((pf_game_state)4), "INVALID") == 0);
}

/* ---- save path ---- */
static void test_save_path(void)
{
    char out[PF_SAVE_PATH_CAPACITY];
    size_t offset = 99;
    CHECK(pf_save_path("/saves", 6, NULL, NES, "Mario Bros (USA).nes", 20, out, sizeof out,
                       &offset) == PF_SAVE_OK);
    CHECK(strcmp(out, "/saves/main/nes/%4Dario%20%42ros%20%28%55%53%41%29.nes%save") == 0);
    CHECK(offset == 7);
    CHECK(strcmp(out + offset, "main/nes/%4Dario%20%42ros%20%28%55%53%41%29.nes%save") == 0);
    CHECK(pf_save_path("/", 1, "card-2", GB, "a/b.c/.hidden", 13, out, sizeof out, &offset) ==
          PF_SAVE_OK);
    CHECK(strcmp(out, "/card-2/gb/a/b.c/%2Ehidden%save") == 0 && offset == 1);
    /* Trailing dots and non-ASCII bytes are encoded; distinct names never collide. */
    CHECK(pf_save_path("/s", 2, "main", NES, "x.", 2, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, "/s/main/nes/x%2E%save") == 0);
    CHECK(pf_save_path("/s", 2, "main", NES, "\xc3\xa9", 2, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, "/s/main/nes/%C3%A9%save") == 0);
    char other[PF_SAVE_PATH_CAPACITY];
    CHECK(pf_save_path("/s", 2, "main", NES, "A", 1, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(pf_save_path("/s", 2, "main", NES, "a", 1, other, sizeof other, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, other) != 0);
    CHECK(pf_save_path("/s", 2, "main", NES, "a%save", 6, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, "/s/main/nes/a%25save%save") == 0);
    CHECK(pf_save_path("/s", 2, "main", SNES, "a", 1, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, "/s/main/snes/a%save") == 0);
    CHECK(pf_save_path("/s", 2, "card", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(strcmp(out, "/s/card/nes/a%save") == 0);
    /* Invalid inputs write "" and offset 0. */
    const char *bad_rel[] = {"", "/a", "a/", "a//b", "../a", "a/..", ".", "a\\b", "a:b"};
    for (size_t i = 0; i < sizeof bad_rel / sizeof *bad_rel; i++) {
        offset = 9;
        memcpy(out, "junk", 5);
        CHECK(pf_save_path("/s", 2, "main", NES, bad_rel[i], strlen(bad_rel[i]), out,
                           sizeof out, &offset) == PF_SAVE_INVALID);
        CHECK(out[0] == '\0' && offset == 0);
    }
    CHECK(pf_save_path("/s", 2, "main", NES, NULL, 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("s", 1, "main", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s/", 3, "main", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s/../t", 7, "main", NES, "a", 1, out, sizeof out, NULL) ==
          PF_SAVE_INVALID);
    CHECK(pf_save_path(NULL, 2, "main", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "Main", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "", NES, "a", 1, out, sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "abcdefghijklmnopqrstuvwxyz0123456", NES, "a", 1, out,
                       sizeof out, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "abcdefghijklmnopqrstuvwxyz012345", NES, "a", 1, out,
                       sizeof out, NULL) == PF_SAVE_OK);
    CHECK(pf_save_path("/s", 2, "main", PF_CATALOG_SYSTEM_COUNT, "a", 1, out, sizeof out,
                       NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "main", NES, "a", 1, NULL, 9, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_path("/s", 2, "main", NES, "a", 1, out, 0, NULL) == PF_SAVE_INVALID);
    /* Root bound: 1023 bytes N, 1024 bytes N+1. */
    static char root[PF_SAVE_MAX_ROOT + 2u];
    memset(root, 'r', sizeof root);
    root[0] = '/';
    CHECK(pf_save_path(root, PF_SAVE_MAX_ROOT, "m", NES, "a", 1, out, sizeof out, NULL) ==
          PF_SAVE_OK);
    CHECK(strlen(out) == PF_SAVE_MAX_ROOT + strlen("/m/nes/a%save"));
    CHECK(pf_save_path(root, PF_SAVE_MAX_ROOT + 1u, "m", NES, "a", 1, out, sizeof out, NULL) ==
          PF_SAVE_INVALID);
    /* Component bound: an encoded leaf of exactly 255 bytes fits, 256 is LIMIT. */
    char name[300];
    size_t raw_leaf = PF_SAVE_MAX_COMPONENT - (sizeof PF_SAVE_LEAF_SUFFIX - 1u);
    memset(name, 'a', raw_leaf + 1u);
    CHECK(pf_save_path("/s", 2, "m", NES, name, raw_leaf, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(pf_save_path("/s", 2, "m", NES, name, raw_leaf + 1u, out, sizeof out, NULL) ==
          PF_SAVE_LIMIT);
    CHECK(out[0] == '\0');
    memset(name, 'b', 257); /* directory components: 255 bytes fit, 256 is LIMIT */
    name[255] = '/';
    name[256] = 'z';
    CHECK(pf_save_path("/s", 2, "m", NES, name, 257, out, sizeof out, NULL) == PF_SAVE_OK);
    name[255] = 'b';
    name[256] = '/';
    name[257] = 'z';
    CHECK(pf_save_path("/s", 2, "m", NES, name, 258, out, sizeof out, NULL) == PF_SAVE_LIMIT);
    memset(name, 'A', 86); /* 85 * 3 = 255 bytes encoded directory, 86 * 3 = 258 */
    name[85] = '/';
    name[86] = 'z';
    CHECK(pf_save_path("/s", 2, "m", NES, name, 87, out, sizeof out, NULL) == PF_SAVE_OK);
    name[85] = 'A';
    name[86] = '/';
    char longer[89];
    memcpy(longer, name, 87);
    longer[87] = 'z';
    CHECK(pf_save_path("/s", 2, "m", NES, longer, 88, out, sizeof out, NULL) == PF_SAVE_LIMIT);
    /* Output bound: exact fit and one byte short. */
    char exact[sizeof "/s/m/nes/a%save"];
    CHECK(pf_save_path("/s", 2, "m", NES, "a", 1, exact, sizeof exact, NULL) == PF_SAVE_OK);
    CHECK(strcmp(exact, "/s/m/nes/a%save") == 0);
    CHECK(pf_save_path("/s", 2, "m", NES, "a", 1, exact, sizeof exact - 1u, NULL) ==
          PF_SAVE_LIMIT);
    CHECK(exact[0] == '\0');
    /* Whole-path bound: a 1023-byte relative path whose letters are all encoded fits below a
     * 1023-byte root, and overflows PF_SAVE_PATH_CAPACITY once the root ID takes 32 bytes. */
    static char wide[1024];
    size_t used = 0;
    while (used + 81u <= 1023u) {
        memset(wide + used, 'Q', 80);
        wide[used + 80] = '/';
        used += 81u;
    }
    memset(wide + used, 'Q', 1023u - used);
    CHECK(pf_save_path("/s", 2, "m", NES, wide, 1023, out, sizeof out, NULL) == PF_SAVE_OK);
    CHECK(pf_save_path(root, PF_SAVE_MAX_ROOT, "m", NES, wide, 1023, out, sizeof out, NULL) ==
          PF_SAVE_OK);
    CHECK(strlen(out) == 4080u);
    CHECK(pf_save_path(root, PF_SAVE_MAX_ROOT, "abcdefghijklmnopqrstuvwxyz012345", NES, wide,
                       1023, out, sizeof out, NULL) == PF_SAVE_LIMIT);
    CHECK(out[0] == '\0');
}

/* ---- session over a scripted adapter and host ---- */
typedef struct {
    /* adapter script */
    pf_runtime_adapter_status prepare, start, cleanup;
    pf_runtime_adapter_status polls[8];
    unsigned poll_count, poll_index;
    int acquire_ok, release_ok;
    unsigned acquired, released, cancels, cleanups, starts;
    /* host script */
    pf_emu_probe_result rom;
    pf_save_status assess, prepare_saves, assess_after;
    pf_save_presence presence_before, presence_after;
    pf_save_inventory before, after;
    unsigned assess_calls, prepare_calls, rom_calls, binds;
    unsigned created;
    const pf_process_request *bound;
    uint64_t bound_timeout;
    pf_game_session *reenter;
    pf_game_status reentry[4];
    pf_game_status callback_reentry[4][4];
    char last_save_relative[PF_SAVE_PATH_CAPACITY];
    char last_save_root[PF_SAVE_MAX_ROOT + 1u];
    char last_rom_root[PF_EMULATOR_MAX_ROOT + 1u];
    uint64_t now;
} mock;

static pf_runtime_adapter_status m_prepare(void *c) { return ((mock *)c)->prepare; }
static pf_runtime_adapter_status m_start(void *c)
{
    mock *m = c;
    m->starts++;
    return m->start;
}
static pf_runtime_adapter_status m_poll(void *c)
{
    mock *m = c;
    if (m->reenter) {
        m->reentry[0] = pf_game_step(m->reenter);
        m->reentry[1] = pf_game_cancel(m->reenter);
        m->reentry[2] = pf_game_start(m->reenter);
        m->reentry[3] = pf_game_prepare(m->reenter, NULL);
    }
    return m->poll_index < m->poll_count ? m->polls[m->poll_index++] : PF_RUNTIME_ADAPTER_RUNNING;
}
static void m_cancel(void *c) { ((mock *)c)->cancels++; }
static pf_runtime_adapter_status m_cleanup(void *c)
{
    mock *m = c;
    m->cleanups++;
    return m->cleanup;
}
static int m_acquire(void *c, pf_runtime_resource r)
{
    mock *m = c;
    if (!m->acquire_ok) {
        return 0;
    }
    m->acquired |= PF_RUNTIME_RES_BIT(r);
    return 1;
}
static int m_release(void *c, pf_runtime_resource r)
{
    mock *m = c;
    m->released |= PF_RUNTIME_RES_BIT(r);
    return m->release_ok;
}
static const pf_runtime_adapter mock_adapter = {m_prepare, m_start, m_poll, m_cancel, m_cleanup,
                                                m_acquire, m_release};

static uint64_t m_clock(void *c) { return ((mock *)c)->now; }

static void m_reenter_all(mock *m, size_t callback)
{
    if (m->reenter) {
        m->callback_reentry[callback][0] = pf_game_prepare(m->reenter, NULL);
        m->callback_reentry[callback][1] = pf_game_start(m->reenter);
        m->callback_reentry[callback][2] = pf_game_step(m->reenter);
        m->callback_reentry[callback][3] = pf_game_cancel(m->reenter);
    }
}

static pf_emu_probe_result h_rom(void *c, const char *root, pf_emulator_span relative)
{
    mock *m = c;
    CHECK(relative.length);
    snprintf(m->last_rom_root, sizeof m->last_rom_root, "%s", root);
    m_reenter_all(m, 0);
    m->rom_calls++;
    return m->rom;
}
static pf_save_status h_assess(void *c, const char *root, const char *relative,
                               pf_save_presence *presence, pf_save_inventory *inventory)
{
    mock *m = c;
    snprintf(m->last_save_root, sizeof m->last_save_root, "%s", root);
    snprintf(m->last_save_relative, sizeof m->last_save_relative, "%s", relative);
    m_reenter_all(m, 1);
    m->assess_calls++;
    int after = m->assess_calls > 1;
    *presence = after ? m->presence_after : m->presence_before;
    *inventory = after ? m->after : m->before;
    return after ? m->assess_after : m->assess;
}
static pf_save_status h_prepare(void *c, const char *root, const char *relative,
                                unsigned *created)
{
    mock *m = c;
    m->prepare_calls++;
    if (!m->reenter) {
        CHECK(strcmp(root, m->last_save_root) == 0 &&
              strcmp(relative, m->last_save_relative) == 0);
    }
    m_reenter_all(m, 2);
    *created = m->created;
    return m->prepare_saves;
}
static void h_bind(void *c, pf_runtime *runtime, const pf_process_request *request,
                   pf_runtime_clock clock, void *clock_context, uint64_t timeout_ms)
{
    mock *m = c;
    m->binds++;
    m_reenter_all(m, 3);
    m->bound = request;
    m->bound_timeout = timeout_ms;
    pf_runtime_init(runtime, &mock_adapter, m, clock, clock_context, timeout_ms);
}

static mock fresh_mock(void)
{
    mock m;
    memset(&m, 0, sizeof m);
    m.prepare = m.start = m.cleanup = PF_RUNTIME_ADAPTER_OK;
    m.acquire_ok = m.release_ok = 1;
    m.rom = PF_EMU_PROBE_REGULAR;
    m.presence_before = m.presence_after = PF_SAVE_ABSENT;
    m.now = 1000;
    return m;
}

static pf_game_session session;
static pf_emu_registry session_registry;

static void session_registry_setup(void)
{
    load_map();
    CHECK(pf_emu_registry_init(&session_registry, PF_EMU_ABI_HOST,
                               PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    pf_emu_descriptor nes = descriptor("nes-front", NES);
    nes.resources = PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_DISPLAY) |
                    PF_RUNTIME_RES_BIT(PF_RUNTIME_RES_INPUT);
    const char *ext[] = {"nes"};
    nes.extensions = ext;
    nes.extension_count = 1;
    CHECK(pf_emu_registry_add(&session_registry, &nes) == PF_EMU_OK);
    pf_emu_descriptor gb = descriptor("gb", GB);
    gb.abi = PF_EMU_ABI_MIPSEL_O32_HF; /* blocked on this host */
    CHECK(pf_emu_registry_add(&session_registry, &gb) == PF_EMU_OK);
    discover_all(&session_registry, PF_EMU_PROBE_REGULAR);
    CHECK(strcmp(session_registry.emulator_root, "/emu") == 0);
}

static pf_game_request nes_request(void)
{
    pf_game_request r = {0};
    r.game_id = "game:v1:main:7:games/Mario.nes";
    r.system = NES;
    r.rom_root = span("/roms/nes");
    r.relative = span("games/Mario.nes");
    r.save_mode = PF_GAME_SAVE_REQUIRED;
    r.save_root = span("/saves");
    return r;
}

static void start_session(mock *m)
{
    pf_game_host host = {h_rom, h_assess, h_prepare, h_bind, m};
    pf_game_session_init(&session, &session_registry, &host, m_clock, m);
}

static void test_session_success(void)
{
    session_registry_setup();
    mock m = fresh_mock();
    m.polls[0] = PF_RUNTIME_ADAPTER_RUNNING;
    m.polls[1] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 2;
    m.created = 4;
    m.presence_before = PF_SAVE_ABSENT;
    m.presence_after = PF_SAVE_PRESENT;
    m.after.files = 1;
    m.after.bytes = 8192;
    start_session(&m);
    CHECK(session.state == PF_GAME_IDLE && session.report.save_after_status == -1);
    pf_game_request r = nes_request();
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(session.state == PF_GAME_READY && m.binds == 0 && m.starts == 0);
    CHECK(strcmp(session.report.emulator_id, "nes-front") == 0);
    CHECK(session.report.emulator_state == PF_EMU_STATE_AVAILABLE);
    CHECK(strcmp(m.last_rom_root, "/roms/nes") == 0);
    CHECK(strcmp(m.last_save_relative, "main/nes/games/%4Dario.nes%save") == 0);
    CHECK(strcmp(m.last_save_root, "/saves") == 0 && m.prepare_calls == 1);
    CHECK(session.report.save_directories_created == 4);
    /* Launch vector: explicit argv, cwd = emulator root, two-entry environment. */
    CHECK(strcmp(session.request.executable, "/emu/bin/frontend") == 0);
    CHECK(strcmp(session.request.cwd, "/emu") == 0);
    CHECK(strcmp(session.request.argv[1], "--core") == 0);
    CHECK(strcmp(session.request.argv[2], "/emu/cores/nes.so") == 0);
    CHECK(strcmp(session.request.argv[3], "/roms/nes/games/Mario.nes") == 0);
    CHECK(session.request.argv[4] == NULL);
    CHECK(strcmp(session.request.envp[0], "LANG=C") == 0);
    CHECK(strcmp(session.request.envp[1],
                 "PF_SAVE_DIR=/saves/main/nes/games/%4Dario.nes%save") == 0);
    CHECK(session.request.envp[2] == NULL);
    /* prepare again while READY is BUSY and changes nothing */
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_BUSY);
    CHECK(session.state == PF_GAME_READY);
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    CHECK(session.state == PF_GAME_RUNNING && m.binds == 1 && m.bound == &session.request);
    CHECK(m.bound_timeout == PF_GAME_DEFAULT_TIMEOUT_MS);
    CHECK(m.acquired == 3u); /* declared DISPLAY | INPUT only */
    CHECK(pf_game_start(&session) == PF_GAME_BUSY);
    CHECK(pf_game_step(&session) == PF_GAME_OK);
    CHECK(pf_game_step(&session) == PF_GAME_EXITED);
    CHECK(session.state == PF_GAME_FINISHED && session.runtime.launcher_restored);
    CHECK(m.released == 3u && m.cleanups == 1 && m.cancels == 0);
    CHECK(session.report.runtime_status == PF_RUNTIME_OK);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_EXITED);
    CHECK(session.report.save_after == PF_SAVE_PRESENT && session.report.save_after_status == 0);
    CHECK(session.report.inventory_after.files == 1 && !session.report.save_shrunk);
    CHECK(pf_game_step(&session) == PF_GAME_EXITED); /* finished: report status is stable */
    CHECK(pf_game_cancel(&session) == PF_GAME_BUSY);
    /* Repeated launch of the same game reuses the session. */
    m.poll_index = 0;
    m.presence_before = PF_SAVE_PRESENT;
    m.before = m.after;
    m.assess_calls = 0;
    m.created = 0;
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(session.report.save_before == PF_SAVE_PRESENT && session.report.save_after_status == -1);
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    CHECK(pf_game_step(&session) == PF_GAME_OK);
    CHECK(pf_game_step(&session) == PF_GAME_EXITED);
    CHECK(m.binds == 2 && !session.report.save_shrunk);
}

static void expect_prepare_failure(pf_game_request r, mock *m, pf_game_status status)
{
    start_session(m);
    CHECK(pf_game_prepare(&session, &r) == status);
    CHECK(session.state == PF_GAME_FINISHED && session.report.status == status);
    CHECK(m->binds == 0 && m->starts == 0);
    CHECK(pf_game_start(&session) == PF_GAME_BUSY);
}

static void test_session_validation(void)
{
    session_registry_setup();
    pf_game_request r = nes_request();
    CHECK(pf_game_prepare(NULL, &r) == PF_GAME_INVALID_REQUEST);
    CHECK(pf_game_start(NULL) == PF_GAME_INVALID_REQUEST);
    CHECK(pf_game_step(NULL) == PF_GAME_INVALID_REQUEST);
    CHECK(pf_game_cancel(NULL) == PF_GAME_INVALID_REQUEST);
    mock m = fresh_mock();
    /* Missing host callbacks or registry reject every prepare. */
    pf_game_host partial = {h_rom, h_assess, h_prepare, NULL, &m};
    pf_game_session_init(&session, &session_registry, &partial, m_clock, &m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_INVALID_REQUEST);
    pf_game_host host = {h_rom, h_assess, h_prepare, h_bind, &m};
    pf_game_session_init(&session, NULL, &host, m_clock, &m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_INVALID_REQUEST);
    pf_game_session_init(&session, &session_registry, &host, NULL, &m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_INVALID_REQUEST);
    /* Request field violations. */
    pf_game_request bad = r;
    bad.game_id = NULL;
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.rom_root = span("roms");
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.relative = span("../Mario.nes");
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.save_mode = (pf_game_save_mode)2;
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.save_root = span("saves");
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.rom_root_id = "Main";
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.system = PF_CATALOG_SYSTEM_COUNT;
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    /* The game ID must be the Q07 identity of root ID, system and path. */
    const char *ids[] = {"game:v1:main:7:games/mario.nes", "game:v1:card:7:games/Mario.nes",
                         "game:v1:main:6:games/Mario.nes", "games/Mario.nes", ""};
    for (size_t i = 0; i < sizeof ids / sizeof *ids; i++) {
        bad = r;
        bad.game_id = ids[i];
        expect_prepare_failure(bad, &m, PF_GAME_ID_MISMATCH);
        CHECK(m.rom_calls == 0 && m.assess_calls == 0);
    }
    bad = r;
    bad.rom_root_id = "card";
    bad.game_id = "game:v1:card:7:games/Mario.nes";
    start_session(&m);
    CHECK(pf_game_prepare(&session, &bad) == PF_GAME_OK);
    CHECK(strncmp(session.save_path, "/saves/card/nes/", 16) == 0);
    m = fresh_mock();
    /* Emulator selection failures carry the registry status and blocker state. */
    bad = r;
    bad.relative = span("games/Mario.zip");
    bad.game_id = "game:v1:main:7:games/Mario.zip";
    expect_prepare_failure(bad, &m, PF_GAME_NO_EMULATOR);
    CHECK(session.report.selection == PF_EMU_UNSUPPORTED_FORMAT && m.rom_calls == 0);
    bad = r;
    bad.emulator_id = "missing";
    expect_prepare_failure(bad, &m, PF_GAME_NO_EMULATOR);
    CHECK(session.report.selection == PF_EMU_NOT_FOUND);
    bad = r;
    bad.emulator_id = "BAD";
    expect_prepare_failure(bad, &m, PF_GAME_INVALID_REQUEST);
    bad = r;
    bad.system = GB;
    bad.relative = span("Tetris.gb");
    bad.game_id = "game:v1:main:3:Tetris.gb";
    expect_prepare_failure(bad, &m, PF_GAME_NO_EMULATOR);
    CHECK(session.report.selection == PF_EMU_NONE_AVAILABLE);
    CHECK(session.report.emulator_state == PF_EMU_STATE_ABI_MISMATCH);
    CHECK(strcmp(session.report.emulator_id, "gb") == 0);
    bad.system = MEGADRIVE;
    bad.relative = span("Sonic.md");
    bad.game_id = "game:v1:main:6:Sonic.md";
    expect_prepare_failure(bad, &m, PF_GAME_NO_EMULATOR);
    CHECK(session.report.selection == PF_EMU_NO_EMULATOR && session.report.emulator_id[0] == 0);
    /* PFEM expansion bound: three 2047-byte ROM paths overflow the 4096-byte argv storage,
     * so the session reports PLAN with the PFEM status and probes nothing. */
    static char deep[1024];
    memset(deep, 'd', 1023);
    for (size_t i = 100; i < 1023; i += 100) {
        deep[i] = '/';
    }
    deep[1023] = '\0';
    static char root[PF_EMULATOR_MAX_ROOT + 1u];
    memset(root, 'r', PF_EMULATOR_MAX_ROOT);
    root[0] = '/';
    static char long_id[PF_GS_MAX_GAME_ID + 1u];
    snprintf(long_id, sizeof long_id, "game:v1:main:9:%s", deep);
    pf_emu_descriptor rep = descriptor("rep", PCE);
    rep.map = &pfem_rep;
    CHECK(pf_emulator_parse(&pfem_rep, pfem_rep_text, sizeof pfem_rep_text - 1u) ==
          PF_EMULATOR_OK);
    CHECK(pf_emu_registry_add(&session_registry, &rep) == PF_EMU_OK);
    discover_all(&session_registry, PF_EMU_PROBE_REGULAR);
    bad = r;
    bad.system = PCE;
    bad.rom_root = (pf_emulator_span){root, PF_EMULATOR_MAX_ROOT};
    bad.relative = span(deep);
    bad.game_id = long_id;
    m = fresh_mock();
    expect_prepare_failure(bad, &m, PF_GAME_PLAN);
    CHECK(session.report.plan == PF_EMULATOR_LIMIT && m.rom_calls == 0);
    CHECK(strcmp(session.report.emulator_id, "rep") == 0);
    /* ROM probe. */
    mock missing = fresh_mock();
    missing.rom = PF_EMU_PROBE_MISSING;
    expect_prepare_failure(r, &missing, PF_GAME_ROM_MISSING);
    CHECK(session.report.rom == PF_EMU_PROBE_MISSING && missing.rom_calls == 1);
    CHECK(missing.assess_calls == 0 && missing.prepare_calls == 0);
    /* Save failures: assessment and preparation statuses are reported; nothing launches. */
    mock save = fresh_mock();
    save.assess = PF_SAVE_ROOT_MISSING;
    expect_prepare_failure(r, &save, PF_GAME_SAVE);
    CHECK(session.report.save == PF_SAVE_ROOT_MISSING);
    save = fresh_mock();
    save.prepare_saves = PF_SAVE_UNSAFE;
    expect_prepare_failure(r, &save, PF_GAME_SAVE);
    CHECK(session.report.save == PF_SAVE_UNSAFE);
    save = fresh_mock();
    save.prepare_saves = PF_SAVE_READ_ONLY;
    expect_prepare_failure(r, &save, PF_GAME_SAVE);
    CHECK(session.report.save == PF_SAVE_READ_ONLY && session.request.envp[1] == NULL);
}

static void test_session_process_string_bound(void)
{
    session_registry_setup();
    char root[PF_EMULATOR_MAX_ROOT + 1u];
    memset(root, 'r', PF_EMULATOR_MAX_ROOT);
    root[0] = '/';
    for (size_t i = 250; i < PF_EMULATOR_MAX_ROOT; i += 250) {
        root[i] = '/';
    }
    pf_game_request r = nes_request();
    r.relative = span("a.nes");
    r.game_id = "game:v1:main:7:a.nes";
    r.rom_root = (pf_emulator_span){root, PF_PROCESS_STRING_MAX - 6u};
    mock m = fresh_mock();
    start_session(&m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(strlen(session.request.argv[3]) == PF_PROCESS_STRING_MAX);
    root[PF_PROCESS_STRING_MAX - 6u] = 'r';
    root[PF_PROCESS_STRING_MAX - 5u] = '\0';
    r.rom_root = (pf_emulator_span){root, PF_PROCESS_STRING_MAX - 5u};
    m = fresh_mock();
    start_session(&m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_PLAN);
    CHECK(session.report.plan == PF_EMULATOR_LIMIT);
    CHECK(m.rom_calls == 0 && m.assess_calls == 0 && m.prepare_calls == 0);
}

static void test_session_save_env_bound(void)
{
    /* PF_SAVE_DIR=<path> must fit PF_GAME_ENV_STRING_MAX (the Q21 string bound). */
    session_registry_setup();
    static char save_root[PF_SAVE_MAX_ROOT + 1u];
    pf_game_request r = nes_request();
    r.relative = span("a.nes");
    r.game_id = "game:v1:main:7:a.nes";
    size_t fixed = strlen(PF_GAME_SAVE_ENV) + strlen("/main/nes/a.nes%save");
    size_t root_length = PF_GAME_ENV_STRING_MAX - fixed;
    memset(save_root, 's', root_length);
    save_root[0] = '/';
    save_root[root_length] = '\0';
    r.save_root = (pf_emulator_span){save_root, root_length};
    mock m = fresh_mock();
    start_session(&m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(strlen(session.request.envp[1]) == PF_GAME_ENV_STRING_MAX);
    CHECK(strcmp(m.last_save_root, save_root) == 0);
    m = fresh_mock();
    start_session(&m);
    save_root[root_length] = 's';
    save_root[root_length + 1u] = '\0';
    r.save_root = (pf_emulator_span){save_root, root_length + 1u};
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_PLAN);
    CHECK(session.report.plan == PF_EMULATOR_LIMIT && m.assess_calls == 0);
}

static void run_outcome(mock m, pf_game_status expected, pf_runtime_status runtime_status,
                        pf_runtime_result result)
{
    start_session(&m);
    pf_game_request r = nes_request();
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    pf_game_status status = pf_game_start(&session);
    for (unsigned i = 0; status == PF_GAME_OK && i < 16; i++) {
        status = pf_game_step(&session);
    }
    CHECK(status == expected);
    CHECK(session.state == PF_GAME_FINISHED && session.report.status == expected);
    CHECK(session.report.runtime_status == runtime_status);
    CHECK(session.report.runtime_result == result);
    CHECK(session.runtime.state == PF_RUNTIME_IDLE && session.runtime.launcher_restored);
    CHECK(session.runtime.held_resources == 0);
    CHECK(m.acquired == m.released || !m.acquire_ok);
}

static void test_session_outcomes(void)
{
    session_registry_setup();
    mock m = fresh_mock();
    m.polls[0] = PF_RUNTIME_ADAPTER_EXIT_NONZERO;
    m.poll_count = 1;
    run_outcome(m, PF_GAME_FAILED, PF_RUNTIME_OK, PF_RUNTIME_RESULT_FAILED);
    m.polls[0] = PF_RUNTIME_ADAPTER_CRASHED; /* unexpected termination */
    run_outcome(m, PF_GAME_CRASHED, PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_CRASHED);
    m.polls[0] = PF_RUNTIME_ADAPTER_FAILED;
    run_outcome(m, PF_GAME_FAILED, PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_FAILED);
    m = fresh_mock();
    m.start = PF_RUNTIME_ADAPTER_FAILED; /* startup failure */
    run_outcome(m, PF_GAME_LAUNCH, PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_FAILED);
    m = fresh_mock();
    m.prepare = PF_RUNTIME_ADAPTER_FAILED;
    run_outcome(m, PF_GAME_LAUNCH, PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_FAILED);
    m = fresh_mock();
    m.acquire_ok = 0;
    run_outcome(m, PF_GAME_LAUNCH, PF_RUNTIME_ERR_RESOURCE, PF_RUNTIME_RESULT_FAILED);
    /* Cleanup failure after a clean exit is RELEASE_FAILED; the launcher is restored. */
    m = fresh_mock();
    m.polls[0] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 1;
    m.cleanup = PF_RUNTIME_ADAPTER_FAILED;
    run_outcome(m, PF_GAME_RELEASE_FAILED, PF_RUNTIME_ERR_RESOURCE,
                PF_RUNTIME_RESULT_RELEASE_FAILED);
    m = fresh_mock();
    m.polls[0] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 1;
    m.release_ok = 0;
    run_outcome(m, PF_GAME_RELEASE_FAILED, PF_RUNTIME_ERR_RESOURCE,
                PF_RUNTIME_RESULT_RELEASE_FAILED);
    /* Timeout: request timeout reaches the binder and the coordinator. */
    m = fresh_mock();
    start_session(&m);
    pf_game_request r = nes_request();
    r.timeout_ms = 50;
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(pf_game_start(&session) == PF_GAME_OK && m.bound_timeout == 50);
    CHECK(pf_game_step(&session) == PF_GAME_OK);
    m.now += 50;
    CHECK(pf_game_step(&session) == PF_GAME_TIMEOUT);
    CHECK(m.cancels == 1 && session.report.runtime_result == PF_RUNTIME_RESULT_TIMEOUT);
}

static void test_session_cancel_and_reentry(void)
{
    session_registry_setup();
    mock m = fresh_mock();
    pf_game_request r = nes_request();
    start_session(&m);
    m.reenter = &session;
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    for (size_t callback = 0; callback < 3; callback++) {
        for (size_t operation = 0; operation < 4; operation++) {
            CHECK(m.callback_reentry[callback][operation] == PF_GAME_REENTRANT);
        }
    }
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    for (size_t operation = 0; operation < 4; operation++) {
        CHECK(m.callback_reentry[3][operation] == PF_GAME_REENTRANT);
    }
    m.reenter = NULL;
    CHECK(pf_game_cancel(&session) == PF_GAME_CANCELLED);
    /* Cancel while READY and RUNNING must not start another process. */
    m = fresh_mock();
    r = nes_request();
    start_session(&m);
    CHECK(pf_game_step(&session) == PF_GAME_BUSY);
    CHECK(pf_game_start(&session) == PF_GAME_BUSY);
    /* Cancel while READY: nothing was bound or started. */
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(pf_game_cancel(&session) == PF_GAME_CANCELLED);
    CHECK(session.state == PF_GAME_FINISHED && m.binds == 0 && m.starts == 0);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_CANCELLED);
    CHECK(pf_game_cancel(&session) == PF_GAME_BUSY);
    /* Cancel while RUNNING: synchronous, leases released, post-run save assessment runs. */
    m.assess_calls = 0;
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    CHECK(pf_game_step(&session) == PF_GAME_OK);
    CHECK(pf_game_cancel(&session) == PF_GAME_CANCELLED);
    CHECK(m.cancels == 1 && m.released == m.acquired && m.cleanups == 1);
    CHECK(session.report.runtime_status == PF_RUNTIME_ERR_CANCELLED);
    CHECK(session.report.save_after_status == PF_SAVE_OK && m.assess_calls == 2);
    /* Callbacks cannot reenter the session. */
    m = fresh_mock();
    m.polls[0] = PF_RUNTIME_ADAPTER_RUNNING;
    m.polls[1] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 2;
    start_session(&m);
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    m.reenter = &session;
    CHECK(pf_game_step(&session) == PF_GAME_OK);
    for (size_t i = 0; i < 4; i++) {
        CHECK(m.reentry[i] == PF_GAME_REENTRANT);
    }
    CHECK(pf_game_step(&session) == PF_GAME_EXITED); /* host reentry during post-run assess */
    CHECK(m.reentry[0] == PF_GAME_REENTRANT);
    m.reenter = NULL;
    /* Save shrinkage is flagged, never repaired. */
    m = fresh_mock();
    m.presence_before = PF_SAVE_PRESENT;
    m.before.files = 2;
    m.before.bytes = 100;
    m.presence_after = PF_SAVE_PRESENT;
    m.after.files = 2;
    m.after.bytes = 99;
    m.polls[0] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 1;
    run_outcome(m, PF_GAME_EXITED, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(session.report.save_shrunk == 1);
    m.after.bytes = 100;
    m.before.files = 2;
    m.before.bytes = 100;
    m.after.files = 1;
    m.assess_after = PF_SAVE_OK;
    run_outcome(m, PF_GAME_EXITED, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(session.report.save_shrunk == 1);
    m.after.files = 2;
    m.assess_after = PF_SAVE_IO;
    run_outcome(m, PF_GAME_EXITED, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(session.report.save_shrunk == 1 && session.report.save_after_status == PF_SAVE_IO);
    /* SAVE_NONE: no save calls, no PF_SAVE_DIR. */
    m = fresh_mock();
    start_session(&m);
    r.save_mode = PF_GAME_SAVE_NONE;
    r.save_root = (pf_emulator_span){NULL, 0};
    CHECK(pf_game_prepare(&session, &r) == PF_GAME_OK);
    CHECK(session.request.envp[1] == NULL && session.save_path[0] == '\0');
    m.polls[0] = PF_RUNTIME_ADAPTER_EXITED;
    m.poll_count = 1;
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    CHECK(pf_game_step(&session) == PF_GAME_EXITED);
    CHECK(m.assess_calls == 0 && m.prepare_calls == 0 && session.report.save_after_status == -1);
}

static pf_emu_meta meta_storage;
static pf_emu_registry meta_registry;

static void test_meta_import(void)
{
    load_map();
    static const char text[] = "PFER 1\n"
        "gb\tgameboy\thost\tconfigured\t0\tdisplay,input\t10\tgb,gbc\n"
        "nes\tnes-stock\tmipsel-o32-hf\tstock\t0\tdisplay,input,audio\t1\t*\n"
        "snes\tsnes-config\thost\tconfigured\t0\tdisplay\t20\tsfc\n";
    CHECK(pf_emu_meta_parse(&meta_storage, text, sizeof text - 1u) == PF_EMULATOR_OK);
    CHECK(meta_storage.count == 3);
    CHECK(pf_emu_registry_init(&meta_registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    CHECK(pf_emu_registry_add_meta(&meta_registry, &pfem, &meta_storage) == PF_EMU_OK);
    CHECK(meta_registry.count == 3 && meta_registry.records[0].system == GB);
    CHECK(meta_registry.records[0].priority == 10 && meta_registry.records[0].extension_count == 2);
    CHECK(meta_registry.records[1].source == PF_EMU_SOURCE_STOCK);
    probe_script script = {.executable = PF_EMU_PROBE_REGULAR, .core = PF_EMU_PROBE_REGULAR};
    pf_emu_probe probe = {probe_file, &script};
    CHECK(pf_emu_registry_discover(&meta_registry, span("/emu"), &probe) == PF_EMU_OK);
    CHECK(meta_registry.records[1].state == PF_EMU_STATE_ABI_MISMATCH);
    pf_emu_descriptor preferred = descriptor("gb-preferred", GB);
    preferred.priority = 5;
    const char *formats[] = {"gb"};
    preferred.extensions = formats; preferred.extension_count = 1;
    CHECK(pf_emu_registry_add(&meta_registry, &preferred) == PF_EMU_OK);
    CHECK(pf_emu_registry_discover(&meta_registry, span("/emu"), &probe) == PF_EMU_OK);
    pf_emu_selection selected;
    CHECK(pf_emu_select(&meta_registry, GB, span("game.gb"), NULL, &selected) == PF_EMU_OK);
    CHECK(strcmp(selected.record->id, "gb-preferred") == 0);
    CHECK(pf_emu_select(&meta_registry, GB, span("game.nes"), NULL, &selected) ==
          PF_EMU_UNSUPPORTED_FORMAT);
    meta_storage.rows[1].abi = PF_EMU_ABI_HOST;
    CHECK(pf_emu_registry_init(&meta_registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    CHECK(pf_emu_registry_add_meta(&meta_registry, &pfem, &meta_storage) == PF_EMU_OK);
    CHECK(pf_emu_registry_discover(&meta_registry, span("/emu"), &probe) == PF_EMU_OK);
    CHECK(meta_registry.records[1].state == PF_EMU_STATE_UNVERIFIED_STOCK);
    pf_emu_meta missing = meta_storage; missing.count--;
    CHECK(pf_emu_registry_init(&meta_registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    CHECK(pf_emu_registry_add_meta(&meta_registry, &pfem, &missing) == PF_EMU_MISSING_METADATA);
    CHECK(meta_registry.count == 0);
    pf_emu_meta no_adapter = meta_storage; no_adapter.rows[0].system = ARCADE;
    CHECK(pf_emu_registry_add_meta(&meta_registry, &pfem, &no_adapter) == PF_EMU_NO_ADAPTER);
    CHECK(meta_registry.count == 0);
    static const char bad[] = "PFER 1\ngb\tx\thost\tconfigured\t1\tdisplay\t0\t*\n";
    CHECK(pf_emu_meta_parse(&meta_storage, bad, sizeof bad - 1u) == PF_EMULATOR_CORRUPT);
    CHECK(meta_storage.count == 0);
}

int main(void)
{
    test_meta_import();
    test_registry_init();
    test_registry_add();
    test_registry_add_pfem();
    test_registry_discover();
    test_accepts();
    test_select();
    test_names();
    test_save_path();
    test_session_success();
    test_session_validation();
    test_session_process_string_bound();
    test_session_save_env_bound();
    test_session_outcomes();
    test_session_cancel_and_reentry();
    puts("gaming runtime: ok");
    return 0;
}
