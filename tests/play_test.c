#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "../apps/graphics-demo/desktop_play.h"
#include "pf_process.h"
#include "pf_widgets.h"
#include "pf_text.h"
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "pf_play.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t fixed_clock(void *context)
{
    (void)context;
    return 0;
}

static const pf_desktop_play_loop host_loop = {fixed_clock, pf_desktop_delay, NULL, NULL};
static unsigned checks;

#define CHECK(expr) do { \
    checks++; \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d %s: %s\n", __FILE__, __LINE__, __func__, #expr); \
        exit(1); \
    } \
} while (0)

static pf_emulator_span span(const char *text)
{
    return (pf_emulator_span){text, strlen(text)};
}

static void test_plan(void)
{
    const char bytes[] = "PFEM 1\narcade\tbin/fake\t\t{rom}\n";
    static pf_emulator_map map;
    static pf_play_plan play;
    char *env[] = {"LANG=C", NULL};
    CHECK(pf_emulator_parse(&map, bytes, sizeof bytes - 1) == PF_EMULATOR_OK);
    CHECK(pf_play_build(&map, 0, span("/emu"), span("/rom"), span("- $;'"), env, &play)
          == PF_EMULATOR_OK);
    CHECK(play.request.argv == play.plan.argv);
    CHECK(play.request.executable == play.plan.argv[0]);
    CHECK(play.request.cwd == play.plan.cwd);
    CHECK(play.request.envp == env);
    CHECK(!strcmp(play.request.argv[0], "/emu/bin/fake"));
    CHECK(!strcmp(play.request.argv[1], "/rom/- $;'"));
    CHECK(play.request.argv[2] == NULL);
    CHECK(!strcmp(play.request.cwd, "/emu"));
    CHECK(pf_play_build(&map, 1, span("/emu"), span("/rom"), span("game"), env, &play)
          == PF_EMULATOR_NO_ADAPTER);
    CHECK(!play.request.argv && !play.request.envp && !play.request.cwd
          && !play.request.executable);
    CHECK(pf_play_build(&map, 0, span("/emu"), span("/rom"), span("game"), env, &play)
          == PF_EMULATOR_OK);
    CHECK(pf_play_build(&map, 0, span("/emu"), span("/rom"), span("game"), NULL, &play)
          == PF_EMULATOR_INVALID);
    CHECK(!play.plan.argc && !play.plan.cwd[0] && !play.plan.storage[0]);
    for (size_t i = 0; i <= PF_EMULATOR_MAX_ARGC; i++) {
        CHECK(!play.plan.argv[i]);
    }
    CHECK(!play.request.argv && !play.request.envp && !play.request.cwd
          && !play.request.executable);
    CHECK(pf_play_build(&map, 0, span("/emu"), span("/rom"), span("game"), env, NULL)
          == PF_EMULATOR_INVALID);
}

static void test_outcomes(void)
{
    for (int status = 0; status <= PF_RUNTIME_ERR_REENTRANT + 1; status++) {
        for (int result = 0; result <= PF_RUNTIME_RESULT_RELEASE_FAILED + 1; result++) {
            pf_gs_outcome want = PF_GS_FAILED;
            if (status == PF_RUNTIME_OK && result == PF_RUNTIME_RESULT_EXITED) {
                want = PF_GS_SUCCESS;
            }
            if ((status == PF_RUNTIME_OK || status == PF_RUNTIME_ERR_CANCELLED)
                && result == PF_RUNTIME_RESULT_CANCELLED) {
                want = PF_GS_CANCELLED;
            }
            CHECK(pf_play_outcome(status, result) == want);
        }
    }
}

static pf_launcher launcher;
static pf_gaming_state store;
static pf_launcher_saved_list list;
static pf_catalog catalog;
static pf_catalog replacement;
static uint32_t matches[20];
static pf_desktop_emulators emulators;
static const char *relative;
static char first[PF_GS_MAX_GAME_ID + 1];
static char root[PF_EMULATOR_MAX_ROOT + 1];
static char emu[PF_EMULATOR_MAX_ROOT + 1];
static char roms[PF_EMULATOR_MAX_ROOT + 1];
static char rom_file[PF_PROCESS_STRING_MAX + 1];
static struct stat original;
static unsigned pairs;
static unsigned scenarios;
static unsigned disabled;

static void press(const char *actions)
{
    const char *keys = "UDLRABYQW";
    for (; *actions; actions++) {
        pf_launcher_input(&launcher, (pf_action)(strchr(keys, *actions) - keys));
    }
}

static void start(void)
{
    memset(&launcher, 0, sizeof launcher);
    pf_gs_init(&store);
    launcher.gaming = &store;
    launcher.saved_list = &list;
    launcher.catalog = &catalog;
    launcher.matches = matches;
    launcher.match_capacity = sizeof matches / sizeof *matches;
    launcher.emulators = &emulators.map;
}

static uint32_t actual_pixels[640 * 480];
static uint32_t reference_pixels[640 * 480];

static void snapshot(const char *reason, const char *outcome)
{
    pf_surface actual = {actual_pixels, 640, 480, 640};
    pf_surface ref = {reference_pixels, 640, 480, 640};
    pf_launcher_draw(&actual, &launcher);
    pf_clear(&ref, PF_COLOR_BG);
    pf_list_row(&ref, 6, 1);
    pf_text_draw(&ref, 65, 378, "PLAY", 2, reason ? PF_COLOR_MUTED : PF_COLOR_TEXT);
    if (reason) {
        pf_text_draw_right(&ref, 604, 389, reason, 1, PF_COLOR_MUTED);
    }
    pf_footer(&ref, "PLAY", !reason, PF_COLOR_GAMING, reason);
    if (outcome) {
        pf_text_draw_right(&ref, 604, 306, outcome, 1, PF_COLOR_MUTED);
    }
    CHECK(!memcmp(actual_pixels + 306 * 640, reference_pixels + 306 * 640,
                  7 * 640 * sizeof(uint32_t)));
    CHECK(!memcmp(actual_pixels + 372 * 640, reference_pixels + 372 * 640,
                  (480 - 372) * 640 * sizeof(uint32_t)));
}

static void map_for(const char *exe, const char *arg)
{
    int n = snprintf(emulators.bytes, sizeof emulators.bytes, "PFEM 1\narcade\t%s\t\t%s\t{rom}\n",
                     exe, arg);
    CHECK(n > 0 && (size_t)n < sizeof emulators.bytes);
    CHECK(pf_emulator_parse(&emulators.map, emulators.bytes, (size_t)n) == PF_EMULATOR_OK);
}

static void map_core(void)
{
    const char bytes[] = "PFEM 1\narcade\tfake\tcore.bin\t{core}\t{rom}\n";
    memcpy(emulators.bytes, bytes, sizeof bytes);
    CHECK(pf_emulator_parse(&emulators.map, emulators.bytes, sizeof bytes - 1) == PF_EMULATOR_OK);
}

static void test_core_row(void)
{
    static const pf_emulator_map empty;
    const char *labels[] = {"core.bin", "STANDALONE", "NOT CONFIGURED"};
    start();
    press("AAA");
    for (unsigned i = 0; i < 3; i++) {
        if (i == 0) {
            map_core();
        } else if (i == 1) {
            map_for("fake", "record");
        } else {
            launcher.emulators = &empty;
        }
        pf_surface actual = {actual_pixels, 640, 480, 640};
        pf_surface ref = {reference_pixels, 640, 480, 640};
        pf_launcher_draw(&actual, &launcher);
        pf_clear(&ref, PF_COLOR_BG);
        pf_text_draw(&ref, 34, 280, "CORE", 2, PF_COLOR_MUTED);
        pf_text_draw_right(&ref, 604, 280, labels[i], 2, PF_COLOR_TEXT);
        CHECK(!memcmp(actual_pixels + 280 * 640, reference_pixels + 280 * 640,
                      14 * 640 * sizeof(uint32_t)));
    }
}

static void test_stale_navigation(void)
{
    const char *routes[] = {"AAAD", "AYBDAD", "AUUAAD", "AUAAD"};
    const pf_screen parents[] = {
        PF_SCREEN_GAMES, PF_SCREEN_GLOBAL_RESULTS, PF_SCREEN_FAVORITES, PF_SCREEN_RECENT
    };
    map_for("fake", "record");
    for (unsigned r = 0; r < 4; r++) {
        for (const char *key = "UDLRBYQW"; *key; key++) {
            start();
            CHECK(pf_gs_set_favorite(&store, first, 1) == PF_GS_OK);
            CHECK(pf_gs_record_play(&store, first, PF_GS_SUCCESS) == PF_GS_OK);
            press(routes[r]);
            launcher.rom_root_id = "other";
            press("A");
            CHECK(!strcmp(launcher.play_reason, "GAME ENTRY CHANGED"));
            char action[] = {*key, 0};
            press(action);
            CHECK(pf_launcher_screen(&launcher) == parents[r]);
            CHECK(!launcher.play_requested);
        }
    }
}

static void test_reason_lifetime(void)
{
    start();
    launcher.emulators = NULL;
    press("AAADA");
    CHECK(!strcmp(launcher.play_reason, "NO EMULATOR MAP"));
    press("BA");
    CHECK(pf_launcher_screen(&launcher) == PF_SCREEN_DETAILS && !launcher.play_reason[0]);
    launcher.emulators = &emulators.map;
    press("DAA");
    CHECK(launcher.play_requested && !strcmp(launcher.play_reason, "LAUNCH IN PROGRESS"));
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(!launcher.play_requested && !launcher.play_reason[0]);
}

static void test_pending_without_map(void)
{
    start();
    map_for("fake", "record");
    press("AAADA");
    CHECK(launcher.play_requested && !launcher.play_reason[0]);
    launcher.emulators = NULL;
    press("A");
    CHECK(!strcmp(launcher.play_reason, "LAUNCH IN PROGRESS"));
    CHECK(launcher.play_requested && !strcmp(launcher.play_id, first));
    snapshot("LAUNCH IN PROGRESS", NULL);
}

static void test_replaced_store(void)
{
    static pf_gaming_state copy;
    start();
    map_for("fake", "record");
    press("AAADA");
    CHECK(launcher.play_requested);
    /* A replacement snapshot can start with the entry store's exact revision. */
    copy = store;
    uint64_t entry_revision = launcher.details_revision;
    pf_launcher_gaming_changed(&launcher);
    launcher.gaming = &copy;
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(copy.history_count == 1 && !store.history_count);
    CHECK(launcher.details_revision == entry_revision && copy.revision != entry_revision);
    press("UA");
    CHECK(!pf_gs_is_favorite(&copy, first));
    pf_surface actual = {actual_pixels, 640, 480, 640};
    pf_surface ref = {reference_pixels, 640, 480, 640};
    pf_launcher_draw(&actual, &launcher);
    pf_clear(&ref, PF_COLOR_BG);
    pf_footer(&ref, "ADD", 0, PF_COLOR_GAMING, "FAVORITES UNAVAILABLE");
    CHECK(!memcmp(actual_pixels + 430 * 640, reference_pixels + 430 * 640,
                  50 * 640 * sizeof(uint32_t)));
}

static void test_routes(void)
{
    static const char *const routes[] = {"AAAD", "AYBDAD", "AUUAAD", "AUAAD"};
    static const char *const reasons[] = {"NO EMULATOR MAP", "NO EMULATOR FOR ARCADE",
        "NO STABLE GAME ID", "GAME ENTRY CHANGED", "LAUNCH IN PROGRESS"};
    static const pf_emulator_map empty;
    map_for("fake", "record");
    for (size_t r = 0; r < 4; r++) {
        for (size_t d = 0; d < 5; d++) {
            start();
            CHECK(pf_gs_set_favorite(&store, first, 1) == PF_GS_OK);
            CHECK(pf_gs_record_play(&store, first, PF_GS_SUCCESS) == PF_GS_OK);
            press(routes[r]);
            CHECK(pf_launcher_screen(&launcher) == PF_SCREEN_DETAILS);
            CHECK(!strcmp(first, launcher.details_id) && launcher.details_focus == 1);
            snapshot(NULL, NULL);
            switch (d) {
            case 0:
                launcher.emulators = NULL;
                break;
            case 1:
                launcher.emulators = &empty;
                break;
            case 2:
                launcher.details_id_ok = 0;
                break;
            case 3:
                launcher.catalog = &replacement;
                launcher.indexed = 0;
                break;
            case 4:
                press("A");
                break;
            }
            snapshot(reasons[d], NULL);
            uint64_t before = store.revision;
            press("A");
            CHECK(launcher.opened == PF_SCREEN_DETAILS && store.revision == before);
            CHECK(launcher.play_requested == (d == 4));
            CHECK(!launcher.gaming_dirty && !strcmp(launcher.play_reason, reasons[d]));
            snapshot(reasons[d], NULL);
            disabled++;
        }
    }
}

static void test_machine(void)
{
    for (int pending = 0; pending < 2; pending++) {
        for (unsigned event = 0; event < 4; event++) {
            start();
            press("AAAD");
            if (pending) {
                press("A");
            }
            if (event == 0) {
                press("A");
                CHECK(launcher.play_requested && !strcmp(launcher.play_id, first));
                CHECK(!launcher.gaming_dirty && !store.history_count);
            } else {
                const pf_runtime_result results[] = {
                    PF_RUNTIME_RESULT_NONE, PF_RUNTIME_RESULT_EXITED,
                    PF_RUNTIME_RESULT_FAILED, PF_RUNTIME_RESULT_CANCELLED};
                pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, results[event]);
                CHECK(!launcher.play_requested);
                CHECK(launcher.gaming_dirty == (pending && event == 1));
                CHECK(store.history_count == (size_t)(pending && event == 1));
                const char *labels[] = {NULL, "LAST PLAY SUCCESS", "LAST PLAY FAILED",
                                        "LAST PLAY CANCELLED"};
                snapshot(NULL, pending ? labels[event] : NULL);
            }
            pairs++;
        }
    }
}

static void check_rom(void)
{
    struct stat now;
    CHECK(stat(rom_file, &now) == 0);
#ifdef __APPLE__
    CHECK(now.st_mtimespec.tv_sec == original.st_mtimespec.tv_sec);
    CHECK(now.st_mtimespec.tv_nsec == original.st_mtimespec.tv_nsec);
#else
    CHECK(now.st_mtim.tv_sec == original.st_mtim.tv_sec);
    CHECK(now.st_mtim.tv_nsec == original.st_mtim.tv_nsec);
#endif
    char bytes[16];
    FILE *file = fopen(rom_file, "rb");
    CHECK(file && fread(bytes, 1, sizeof bytes, file) == strlen("synthetic ROM\n"));
    CHECK(!memcmp(bytes, "synthetic ROM\n", strlen("synthetic ROM\n")));
    CHECK(fclose(file) == 0);
}

static void test_process(const char *arg, const char *exe, pf_runtime_status status,
                         pf_runtime_result result)
{
    start();
    map_for(exe, arg);
    press("AAADAA");
    CHECK(launcher.play_requested && !strcmp(launcher.play_id, first));
    CHECK(!strcmp(launcher.play_id + launcher.play_path_offset, relative));
    CHECK(launcher.play_record == 0 && launcher.play_system == 0);
    static pf_play_plan play;
    char *env[] = {"LANG=C", NULL};
    CHECK(pf_play_build(launcher.emulators, launcher.play_system, span(emu), span(roms),
                        span(launcher.play_id + launcher.play_path_offset), env, &play)
          == PF_EMULATOR_OK);
    pf_process process;
    pf_runtime rt;
    pf_process_runtime_init(&rt, &process, &play.request, pf_desktop_clock, NULL, 0);
    CHECK(pf_runtime_launch(&rt, PF_RUNTIME_RES_ALL) == PF_RUNTIME_OK);
    pf_runtime_status step = pf_runtime_step(&rt);
    while (rt.state != PF_RUNTIME_IDLE) {
        const struct timespec delay = {0, 1000000};
        nanosleep(&delay, NULL);
        step = pf_runtime_step(&rt);
    }
    CHECK(rt.launcher_restored && !rt.held_resources && !rt.foreground_owner);
    CHECK(step == status && rt.last_result == result);
    pf_launcher_play_finished(&launcher, step, rt.last_result);
    CHECK(!launcher.play_requested);
    int ok = result == PF_RUNTIME_RESULT_EXITED;
    CHECK(store.history_count == (size_t)ok && launcher.gaming_dirty == ok);
    snapshot(NULL, ok ? "LAST PLAY SUCCESS" : "LAST PLAY FAILED");
    if (ok) {
        CHECK(!strcmp(store.history[0].game_id, first) && store.history[0].play_count == 1);
        CHECK(pf_gs_save(&store, "store") == PF_GS_OK);
        pf_gs_init(&store);
        CHECK(pf_gs_load(&store, "store") == PF_GS_OK);
        CHECK(store.history_count == 1 && !strcmp(store.history[0].game_id, first));
        CHECK(store.history[0].play_count == 1);
    }
    check_rom();
    scenarios++;
}

static void test_capture(void)
{
    start();
    map_for("fake", "record");
    for (unsigned i = 0; i < PF_GS_MAX_HISTORY; i++) {
        char id[64];
        snprintf(id, sizeof id, "game:v1:main:0:%u", i);
        CHECK(pf_gs_record_play(&store, id, PF_GS_SUCCESS) == PF_GS_OK);
    }
    press("AAADABDA");
    CHECK(strcmp(launcher.details_id, first) && !strcmp(launcher.play_id, first));
    press("DA");
    CHECK(launcher.play_record == 0 && !strcmp(launcher.play_id, first));
    launcher.catalog = &replacement;
    launcher.indexed = 0;
    pf_desktop_play(&launcher, emu, roms, NULL, NULL, &host_loop);
    CHECK(store.history_count == PF_GS_MAX_HISTORY && !strcmp(store.history[0].game_id, first));
    CHECK(!strcmp(store.history[PF_GS_MAX_HISTORY - 1].game_id, "game:v1:main:0:1"));
    CHECK(store.history[0].play_count == 1 && launcher.gaming_dirty);
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(store.history[0].play_count == 1);
    launcher.catalog = &catalog;
    launcher.indexed = 0;
    snapshot(NULL, NULL);
    press("BUAD");
    CHECK(!strcmp(launcher.details_id, first));
    snapshot(NULL, "LAST PLAY SUCCESS");
    check_rom();
}

static void test_calls(void)
{
    FILE *file = fopen("emu/calls", "rb");
    CHECK(file != NULL);
    char executable[PF_PROCESS_STRING_MAX + 1];
    CHECK(snprintf(executable, sizeof executable, "%s/fake", emu) < (int)sizeof executable);
    const char *fields[] = {emu, executable, "record", rom_file, "LANG=C"};
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        char bytes[PF_PROCESS_STRING_MAX + 1];
        size_t length = strlen(fields[i]) + 1;
        CHECK(length <= sizeof bytes);
        CHECK(fread(bytes, 1, length, file) == length);
        CHECK(!memcmp(bytes, fields[i], length));
    }
    CHECK(fgetc(file) == EOF && !ferror(file));
    CHECK(fclose(file) == 0);
    CHECK(unlink("emu/calls") == 0);
}

static void test_maps(void)
{
    FILE *vectors = fopen("map-statuses", "r");
    CHECK(vectors != NULL);
    char name[32];
    char status[16];
    unsigned cases = 0;
    while (fscanf(vectors, "%31s %15s", name, status) == 2) {
        cases++;
        int valid = !strcmp(status, "OK");
        FILE *log = tmpfile();
        CHECK(log != NULL);
        if (!strcmp(name, "fifo.pfem")) {
            alarm(3);
        }
        CHECK(!!pf_desktop_load_emulators(&emulators, name, log) == valid);
        alarm(0);
        rewind(log);
        if (!valid) {
            char line[128];
            char expected[128];
            snprintf(expected, sizeof expected, "Emulator map %s (%s)\n", status, name);
            CHECK(fgets(line, sizeof line, log));
            if (strcmp(line, expected)) {
                fprintf(stderr, "expected %sreceived %s", expected, line);
            }
            CHECK(!strcmp(line, expected) && fgetc(log) == EOF);
        } else {
            CHECK(fgetc(log) == EOF);
        }
        CHECK(fclose(log) == 0);
    }
    FILE *meta_log = tmpfile();
    CHECK(meta_log != NULL);
    const pf_emulator_map *loaded = pf_desktop_load_emulators(&emulators, "valid.pfem", meta_log);
    CHECK(loaded != NULL);
    CHECK(pf_desktop_load_metadata(&emulators, loaded, "valid.pfer", meta_log) == loaded);
    CHECK(fgetc(meta_log) == EOF);
    CHECK(pf_desktop_load_metadata(&emulators, loaded, "invalid.pfer", meta_log) == NULL);
    rewind(meta_log);
    char failure[128];
    CHECK(fgets(failure, sizeof failure, meta_log));
    CHECK(strstr(failure, "Emulator metadata CORRUPT (invalid.pfer)") != NULL);
    CHECK(fclose(meta_log) == 0);
    CHECK(feof(vectors) && !ferror(vectors) && cases == 15);
    CHECK(fclose(vectors) == 0);
    printf("desktop PFEM: %u file status vectors agree with Python\n", cases);
}

static void test_other_system(void)
{
    start();
    const char bytes[] = "PFEM 1\natari\tfake\t\t{rom}\n";
    memcpy(emulators.bytes, bytes, sizeof bytes);
    CHECK(pf_emulator_parse(&emulators.map, emulators.bytes, sizeof bytes - 1) == PF_EMULATOR_OK);
    press("ADAADA");
    CHECK(launcher.play_requested && launcher.play_system == 1);
    CHECK(launcher.play_record == launcher.details_record && launcher.play_record > 0);
    CHECK(!strcmp(launcher.play_id, launcher.details_id) && strcmp(first, launcher.play_id));
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(!strcmp(store.history[0].game_id, launcher.details_id));
    snapshot(NULL, "LAST PLAY SUCCESS");
}

static void test_two_digit_path(void)
{
    static const char bytes[] = "PFEM 1\nsnes\tfake\t\t{rom}\n";
    const char *path = "SFC/龍の峠 (China) (Zh).sfc";
    const char *id = "game:v1:main:12:SFC/龍の峠 (China) (Zh).sfc";
    start();
    CHECK(pf_emulator_parse(&emulators.map, bytes, sizeof bytes - 1) == PF_EMULATOR_OK);
    CHECK(pf_gs_set_favorite(&store, id, 1) == PF_GS_OK);
    press("AUUAADA");
    CHECK(launcher.play_requested && launcher.play_system == 12);
    CHECK(!strcmp(launcher.play_id, id));
    CHECK(!strcmp(launcher.play_id + launcher.play_path_offset, path));
}

static void test_longest_reason(void)
{
    start();
    map_for("fake", "record");
    press("ADDDDAAD");
    CHECK(launcher.opened == PF_SCREEN_DETAILS && launcher.platform == 4);
    snapshot("NO EMULATOR FOR GAME BOY ADVANCE", NULL);
    press("A");
    CHECK(!launcher.play_requested);
}

static void test_completion_guards(void)
{
    start();
    map_for("fake", "record");
    press("AAAD");
    /* An external edit must still be detected after our own successful history edit. */
    CHECK(pf_gs_set_favorite(&store, first, 1) == PF_GS_OK);
    uint64_t external = store.revision;
    press("A");
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(launcher.details_revision != external && launcher.details_revision != store.revision);
    CHECK(launcher.gaming_dirty);
    press("A");
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_FAILED);
    CHECK(launcher.gaming_dirty && store.history_count == 1 && store.history[0].play_count == 1);

    start();
    press("AAAD");
    store.next_seq = UINT32_MAX;
    press("A");
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(!launcher.gaming_dirty && !store.history_count);
    snapshot(NULL, "LAST PLAY SUCCESS");

    start();
    launcher.gaming = NULL;
    press("AAAA");
    CHECK(launcher.play_requested);
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(!launcher.play_requested && !launcher.gaming_dirty);
    snapshot(NULL, "LAST PLAY SUCCESS");

    start();
    press("AAADABBA");
    CHECK(launcher.play_requested);
    pf_launcher_play_finished(NULL, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(launcher.play_requested);
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(store.history_count == 1);
    /* Unrepresentable root IDs on both catalog-backed routes. Saved lists need a real ID
     * to resolve a row, so their isolated eligibility check is injected in test_routes. */
    const char *routes[] = {"AAA", "AYBDA"};
    for (unsigned i = 0; i < 2; i++) {
        start();
        launcher.rom_root_id = "Bad:root";
        press(routes[i]);
        CHECK(!launcher.details_id_ok && launcher.opened == PF_SCREEN_DETAILS);
        snapshot("NO STABLE GAME ID", NULL);
        press("A");
        CHECK(!launcher.play_requested);
    }
}

static void test_saved_finish(void)
{
    start();
    map_for("fake", "record");
    press("AAADABBUA");
    CHECK(launcher.opened == PF_SCREEN_RECENT && launcher.play_requested && list.count == 0);
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(list.count == 1 && list.records[0] == 0 && !strcmp(launcher.saved_focus_id, first));
    press("ADA");
    CHECK(launcher.play_requested);
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(launcher.details_revision == store.revision && store.history[0].play_count == 2);
    press("UA");
    CHECK(pf_gs_is_favorite(&store, first));

    /* The app can detach the catalog while the child owns the foreground. */
    press("DAB");
    launcher.catalog = NULL;
    launcher.indexed = 0;
    pf_launcher_play_finished(&launcher, PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(launcher.opened == 1 && store.history[0].play_count == 3);
}

static void test_input_types(void)
{
    const char *paths[] = {rom_file, "emu/fake", "emu/core.bin"};
    for (size_t i = 0; i < sizeof paths / sizeof *paths; i++) {
        CHECK(rename(paths[i], "parked") == 0);
        for (int directory = 0; directory <= 1; directory++) {
            if (directory) {
                CHECK(mkdir(paths[i], 0700) == 0);
            }
            start();
            map_core();
            press("AAADA");
            FILE *log = tmpfile();
            CHECK(log != NULL);
            pf_desktop_play(&launcher, emu, roms, NULL, log, &host_loop);
            rewind(log);
            char line[128];
            CHECK(fgets(line, sizeof line, log));
            CHECK(!strcmp(line, "action=play status=ARGUMENT result=NONE\n"));
            CHECK(fgetc(log) == EOF && !ferror(log));
            CHECK(fclose(log) == 0);
            CHECK(!store.history_count && !launcher.gaming_dirty && !launcher.play_requested);
            if (directory) {
                CHECK(rmdir(paths[i]) == 0);
            }
        }
        CHECK(rename("parked", paths[i]) == 0);
    }
    check_rom();
}

static void test_desktop_rejections(void)
{
    const char *roots[] = {"emu", NULL};
    for (unsigned i = 0; i < 2; i++) {
        start();
        map_for("fake", "record");
        press("AAADA");
        pf_desktop_play(&launcher, roots[i], roms, NULL, NULL, &host_loop);
        CHECK(!store.history_count && !launcher.gaming_dirty && !launcher.play_requested);
        snapshot(NULL, "LAST PLAY FAILED");
        check_rom();
    }
    const char *files[] = {NULL, "emu/link", "emu/core"};
    for (unsigned i = 0; i < 3; i++) {
        if (files[i]) {
            CHECK(symlink("fake", files[i]) == 0);
        }
        start();
        if (i == 1) {
            map_for("link", "record");
        } else if (i == 2) {
            const char bytes[] = "PFEM 1\narcade\tfake\tcore\t{core}\t{rom}\n";
            memcpy(emulators.bytes, bytes, sizeof bytes);
            CHECK(pf_emulator_parse(&emulators.map, emulators.bytes, sizeof bytes - 1)
                  == PF_EMULATOR_OK);
        } else {
            map_for("fake", "record");
        }
        press("AAADA");
        if (i == 0) {
            /* The path at request time is stable, but its final filesystem hop can change. */
            CHECK(rename(rom_file, "roms/original") == 0);
            CHECK(symlink("original", rom_file) == 0);
        }
        pf_desktop_play(&launcher, emu, roms, NULL, NULL, &host_loop);
        CHECK(!store.history_count && !launcher.gaming_dirty && !launcher.play_requested);
        snapshot(NULL, "LAST PLAY FAILED");
        CHECK(access("emu/calls", F_OK) == -1);
        if (files[i]) {
            CHECK(unlink(files[i]) == 0);
        }
        if (i == 0) {
            CHECK(unlink(rom_file) == 0 && rename("roms/original", rom_file) == 0);
        }
        check_rom();
    }
}

/* Q31: Details Play reasons from a discovered registry. Every reason is pixel-checked in the
 * reason column and footer, and A must not request a launch while one is shown. */
static pf_emu_registry reasons_registry;
static struct {
    pf_emu_probe_result exe;
    pf_emu_probe_result core;
} probe_script;

static pf_emu_probe_result scripted_probe(void *context, pf_emu_role role, const char *root,
                                          pf_emulator_span path)
{
    (void)context;
    (void)root;
    (void)path;
    return role == PF_EMU_ROLE_CORE ? probe_script.core : probe_script.exe;
}

typedef struct {
    pf_emu_abi abi;
    pf_emu_source source;
    unsigned resources;
    unsigned priority;
    const char *extension;
    uint32_t system;
    const char *id;
} reason_record;

static void add_record(const reason_record *r)
{
    const char *const extensions[] = {r->extension};
    pf_emu_descriptor d = {0};
    d.id = r->id ? r->id : "emu";
    d.map = &emulators.map;
    d.system = r->system;
    d.abi = r->abi ? r->abi : PF_EMU_ABI_HOST;
    d.source = r->source;
    d.resources = r->resources ? r->resources : PF_RUNTIME_RES_ALL;
    d.priority = r->priority;
    d.extensions = r->extension ? extensions : NULL;
    d.extension_count = r->extension ? 1u : 0u;
    CHECK(pf_emu_registry_add(&reasons_registry, &d) == PF_EMU_OK);
}

static void expect_reason(const char *reason)
{
    press("AAAD");
    CHECK(pf_launcher_screen(&launcher) == PF_SCREEN_DETAILS && launcher.details_focus == 1);
    snapshot(reason, NULL);
    press("A");
    CHECK(launcher.play_requested == !reason);
    CHECK(!strcmp(launcher.play_reason, reason ? reason : ""));
    if (!reason) {
        CHECK(!strcmp(launcher.play_id, first));
    }
    disabled += reason != NULL;
}

static void registry_case(const reason_record *records, size_t count, unsigned available,
                          int discover, const char *reason)
{
    start();
    CHECK(pf_emu_registry_init(&reasons_registry, PF_EMU_ABI_HOST, available) == PF_EMU_OK);
    for (size_t i = 0; i < count; i++) {
        add_record(&records[i]);
    }
    if (discover) {
        pf_emu_probe probe = {scripted_probe, NULL};
        CHECK(pf_emu_registry_discover(&reasons_registry, span("/emu"), &probe) == PF_EMU_OK);
    }
    launcher.emulator_registry = &reasons_registry;
    expect_reason(reason);
}

static void test_registry_reasons(void)
{
    static const struct {
        pf_emu_probe_result exe;
        const char *reason;
    } probes[] = {
        {PF_EMU_PROBE_REGULAR, NULL},
        {PF_EMU_PROBE_MISSING, "EMULATOR NOT INSTALLED"},
        {PF_EMU_PROBE_NOT_REGULAR, "EMULATOR FILE INVALID"},
        {PF_EMU_PROBE_NOT_EXECUTABLE, "EMULATOR NOT EXECUTABLE"},
        {PF_EMU_PROBE_ERROR, "EMULATOR CHECK FAILED"},
    };
    const reason_record plain = {0};
    const char *dot = strrchr(relative, '.');
    CHECK(dot && dot[1]);
    char extension[PF_EMU_MAX_EXTENSION + 1];
    CHECK(strlen(dot + 1) <= PF_EMU_MAX_EXTENSION);
    strcpy(extension, dot + 1);
    for (char *c = extension; *c; c++) {
        if (*c >= 'A' && *c <= 'Z') {
            *c = (char)(*c - 'A' + 'a');
        }
    }
    map_for("fake", "record");
    probe_script.core = PF_EMU_PROBE_REGULAR;
    for (size_t i = 0; i < sizeof probes / sizeof *probes; i++) {
        probe_script.exe = probes[i].exe;
        registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 1, probes[i].reason);
    }
    probe_script.exe = PF_EMU_PROBE_REGULAR;
    registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 0, "EMULATOR NOT CHECKED");
    const reason_record mips = {.abi = PF_EMU_ABI_MIPSEL_O32_HF};
    registry_case(&mips, 1, PF_RUNTIME_RES_ALL, 1, "EMULATOR ABI MISMATCH");
    const reason_record stock = {.source = PF_EMU_SOURCE_STOCK};
    registry_case(&stock, 1, PF_RUNTIME_RES_ALL, 1, "STOCK EMULATOR NOT VERIFIED");
    registry_case(&plain, 1, PF_RUNTIME_RES_DISPLAY | PF_RUNTIME_RES_INPUT, 1,
                  "DEVICE RESOURCE UNAVAILABLE");
    const reason_record other_format = {.extension = "nes"};
    registry_case(&other_format, 1, PF_RUNTIME_RES_ALL, 1, "FORMAT NOT SUPPORTED");
    const reason_record same_format = {.extension = extension};
    registry_case(&same_format, 1, PF_RUNTIME_RES_ALL, 1, NULL);
    /* A format-compatible available record wins over a preferred blocked one... */
    const reason_record mixed[] = {
        {.abi = PF_EMU_ABI_MIPSEL_O32_HF, .priority = 1, .id = "a-blocked"},
        {.priority = 200, .id = "z-available"},
    };
    registry_case(mixed, 2, PF_RUNTIME_RES_ALL, 1, NULL);
    /* ...and with none available the preferred (lowest priority) blocker explains it. */
    const reason_record blocked[] = {
        {.source = PF_EMU_SOURCE_STOCK, .priority = 9, .id = "b-stock"},
        {.abi = PF_EMU_ABI_MIPSEL_O32_HF, .priority = 3, .id = "c-mips"},
        {.extension = "nes", .priority = 0, .id = "a-other-format"},
    };
    registry_case(blocked, 3, PF_RUNTIME_RES_ALL, 1, "EMULATOR ABI MISMATCH");
    /* Cores: probed only for rows that declare one. */
    map_core();
    probe_script.core = PF_EMU_PROBE_MISSING;
    registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 1, "CORE NOT INSTALLED");
    probe_script.core = PF_EMU_PROBE_NOT_REGULAR;
    registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 1, "CORE FILE INVALID");
    probe_script.core = PF_EMU_PROBE_REGULAR;
    registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 1, NULL);
    map_for("fake", "record");
    /* Q24 precedence is kept: no record for the system, then unstable ID, then the map. */
    const char atari[] = "PFEM 1\natari\tfake\t\t{rom}\n";
    memcpy(emulators.bytes, atari, sizeof atari);
    CHECK(pf_emulator_parse(&emulators.map, emulators.bytes, sizeof atari - 1) == PF_EMULATOR_OK);
    const reason_record elsewhere = {.system = 1};
    registry_case(&elsewhere, 1, PF_RUNTIME_RES_ALL, 1, "NO EMULATOR FOR ARCADE");
    map_for("fake", "record");
    start();
    launcher.emulator_registry = &reasons_registry; /* still serves system 1 only */
    press("AAAD");
    launcher.details_id_ok = 0;
    snapshot("NO EMULATOR FOR ARCADE", NULL);
    registry_case(&plain, 1, PF_RUNTIME_RES_ALL, 1, NULL);
    launcher.play_requested = 0;
    launcher.details_id_ok = 0;
    snapshot("NO STABLE GAME ID", NULL);
    launcher.details_id_ok = 1;
    launcher.emulators = NULL;
    snapshot("NO EMULATOR MAP", NULL);
    launcher.emulators = &emulators.map;
    snapshot(NULL, NULL);
    press("A");
    CHECK(launcher.play_requested);
    snapshot("LAUNCH IN PROGRESS", NULL);
    /* An empty registry serves nothing. */
    CHECK(pf_emu_registry_init(&reasons_registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL)
          == PF_EMU_OK);
    launcher.play_requested = 0;
    snapshot("NO EMULATOR FOR ARCADE", NULL);
}

/* Q31 desktop refresh: Details reflects the files present now, only while no launch is
 * pending, and falls back to Q24 reasons when discovery is impossible. */
static void test_refresh(void)
{
    start();
    map_for("absent", "record");
    pf_desktop_refresh_emulators(&launcher, emu);
    CHECK(!launcher.emulator_registry); /* not on Details */
    press("AAAD");
    pf_desktop_refresh_emulators(&launcher, emu);
    CHECK(launcher.emulator_registry);
    snapshot("EMULATOR NOT INSTALLED", NULL);
    press("A");
    CHECK(!launcher.play_requested && !strcmp(launcher.play_reason, "EMULATOR NOT INSTALLED"));
    map_for("fake", "record");
    snapshot("EMULATOR NOT INSTALLED", NULL); /* stale until the next refresh */
    pf_desktop_refresh_emulators(&launcher, emu);
    snapshot(NULL, NULL);
    press("A");
    CHECK(launcher.play_requested);
    pf_desktop_refresh_emulators(&launcher, emu);
    CHECK(!launcher.emulator_registry);
    snapshot("LAUNCH IN PROGRESS", NULL);
    launcher.play_requested = 0;
    pf_desktop_refresh_emulators(&launcher, NULL);
    CHECK(!launcher.emulator_registry);
    pf_desktop_refresh_emulators(&launcher, "emu"); /* relative root: discovery refuses */
    CHECK(!launcher.emulator_registry);
    map_for("absent", "record");
    snapshot(NULL, NULL); /* Q24 path: launch is attempted and fails in the session */
    launcher.emulators = NULL;
    pf_desktop_refresh_emulators(&launcher, emu);
    CHECK(!launcher.emulator_registry);
    snapshot("NO EMULATOR MAP", NULL);
    pf_desktop_refresh_emulators(NULL, emu);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 || (argc == 3 && !strcmp(argv[2], "--portable")));
    CHECK(chdir(argv[1]) == 0);
    test_plan();
    test_outcomes();
    int portable = argc == 3;
    CHECK(pf_catalog_open(&catalog, portable ? "catalog/golden.pfc" : "games.pfc"));
    CHECK(pf_catalog_open(&replacement, portable ? "catalog/empty.pfc" : "replaced.pfc"));
    pf_game game;
    char path[PF_CATALOG_MAX_STRING + 1];
    CHECK(pf_catalog_get(&catalog, 0, &game));
    CHECK(pf_catalog_string(&catalog, game.path, path, sizeof path));
    CHECK(pf_storage_game_id("main", game.system, path, strlen(path), first, sizeof first)
          == PF_STORAGE_OK);
    relative = path;
    test_core_row();
    test_stale_navigation();
    test_reason_lifetime();
    test_pending_without_map();
    test_replaced_store();
    test_routes();
    test_machine();
    test_other_system();
    test_two_digit_path();
    test_longest_reason();
    test_completion_guards();
    test_saved_finish();
    test_registry_reasons();
    if (!portable) {
        CHECK(getcwd(root, sizeof root));
        CHECK(snprintf(emu, sizeof emu, "%s/emu", root) < (int)sizeof emu);
        CHECK(snprintf(roms, sizeof roms, "%s/roms", root) < (int)sizeof roms);
        CHECK(snprintf(rom_file, sizeof rom_file, "%s/%s", roms, relative) < (int)sizeof rom_file);
        CHECK(stat(rom_file, &original) == 0);
        test_maps();
        test_refresh();
        test_input_types();
        test_desktop_rejections();
        test_capture();
        test_calls();
        test_process("record", "fake", PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
        test_calls();
        test_process("1", "fake", PF_RUNTIME_OK, PF_RUNTIME_RESULT_FAILED);
        test_process("signal", "fake", PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_CRASHED);
        test_process("record", "missing", PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_FAILED);
    }
    CHECK(scenarios == (portable ? 0u : 4u));
    CHECK(disabled == 33u); /* 20 Q24 routes + 13 Q31 registry reasons */
    pf_catalog_close(&replacement);
    pf_catalog_close(&catalog);
    printf("play-test: %u checks, 72 status/result pairs, %u/8 state/events, "
           "%u/33 disabled routes, %u host process cases\n", checks, pairs, disabled, scenarios);
    return 0;
}
