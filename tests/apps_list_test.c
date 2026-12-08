#define _FILE_OFFSET_BITS 64
#include "tools/apps_seed.h"
#include "../apps/graphics-demo/desktop_apps.h"
#include "pf_text.h"
#include "pf_widgets.h"

static unsigned checks;
#define CHECK(expr) do { \
    ++checks; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d %s: %s\n", __FILE__, __LINE__, __func__, #expr); \
        exit(1); \
    } \
} while (0)

static unsigned char bytes[PF_REGISTRY_MAX_BYTES];
static pf_launcher state;
static uint32_t pixels[640 * 480];
static pf_surface surface = {pixels, 640, 480, 640};

static void open_apps(unsigned count, unsigned first)
{
    pf_registry view;
    CHECK(pf_registry_open(&view, bytes, apps_seed(bytes, count, first)) == PF_REGISTRY_OK);
    state = (pf_launcher){0};
    pf_launcher_set_registry(&state, PF_APPS_READY, &view);
    pf_launcher_input(&state, PF_RIGHT);
    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
}

static void test_navigation(void)
{
    const unsigned counts[] = {0, 1, 7, 8, 128};
    for (unsigned c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        unsigned count = counts[c];
        open_apps(count, 21);
        pf_launcher base = state;
        for (unsigned i = 0; i < count || (!count && !i); ++i) {
            for (unsigned a = 0; a < PF_ACTION_COUNT; ++a) {
                state = base;
                state.app_index = i;
                pf_launcher_input(&state, (pf_action)a);
                pf_screen expected = PF_SCREEN_APPS;
                unsigned row = i;
                if (a == PF_ACCEPT && count) {
                    expected = PF_SCREEN_APP_DETAILS;
                } else if (a == PF_BACK) {
                    expected = PF_SCREEN_HOME;
                } else if (a == PF_DOWN && i + 1 < count) {
                    ++row;
                } else if (a == PF_UP && i) {
                    --row;
                } else if ((a == PF_PAGE_PREV || a == PF_LEFT) && i >= 7) {
                    row -= 7;
                } else if ((a == PF_PAGE_NEXT || a == PF_RIGHT) && (i / 7 + 1) * 7 < count) {
                    row = i + 7 < count ? i + 7 : count - 1;
                }
                CHECK(pf_launcher_screen(&state) == expected);
                CHECK(state.app_index == row);
                CHECK(state.selected == 1);
            }
        }
    }
}

static const char *row_label(const pf_registry_entry *row)
{
    return row->state == PF_APP_INVALID ? row->directory : row->name;
}

/* These replacement fixtures change both directory and label at every overlapping slot. */
static void reload_apps(const unsigned char *data, size_t size)
{
    pf_registry view;
    CHECK(pf_registry_open(&view, data, size) == PF_REGISTRY_OK);
    for (unsigned i = 0; i < state.registry.count && i < view.count; ++i) {
        pf_registry_entry old, next;
        CHECK(pf_registry_get(&state.registry, i, &old));
        CHECK(pf_registry_get(&view, i, &next));
        CHECK(strcmp(old.directory, next.directory) != 0);
        CHECK(strcmp(row_label(&old), row_label(&next)) != 0);
    }
    pf_launcher_set_registry(&state, PF_APPS_READY, &view);
    CHECK(state.registry.count == view.count);
}

static void expect_row(unsigned slot, const char *directory, const char *label)
{
    pf_registry_entry row;
    CHECK(pf_registry_get(&state.registry, slot, &row));
    if (strcmp(row.directory, directory) || strcmp(row_label(&row), label)) {
        fprintf(stderr, "slot %u expected %s / %s, received %s / %s\n",
                slot, directory, label, row.directory, row_label(&row));
    }
    CHECK(!strcmp(row_label(&row), label));
    CHECK(!strcmp(row.directory, directory));
}

static void test_identity(void)
{
    static unsigned char replacement[8 + 2 * PF_REGISTRY_RECORD_SIZE];
    open_apps(21, 0);
    pf_launcher_input(&state, PF_PAGE_NEXT);
    pf_launcher_input(&state, PF_PAGE_NEXT);
    for (unsigned i = 14; i < 20; ++i) {
        pf_launcher_input(&state, PF_DOWN);
    }
    pf_launcher_input(&state, PF_ACCEPT);
    reload_apps(replacement, apps_seed(replacement, 2, 19));
    expect_row(0, "app.019", "Demo 019");
    expect_row(1, "app.020", "Demo 020");
    CHECK(!strcmp(state.app_directory, "app.020"));
    for (unsigned a = 0; a < PF_ACTION_COUNT; ++a) {
        pf_launcher trial = state;
        pf_launcher_input(&trial, (pf_action)a);
        pf_screen want = a == PF_BACK ? PF_SCREEN_APPS : PF_SCREEN_APP_DETAILS;
        CHECK(pf_launcher_screen(&trial) == want);
        CHECK(trial.app_index == 1);
        CHECK(!trial.play_requested && !trial.gaming_dirty);
    }
    reload_apps(bytes, apps_seed(bytes, 0, 0));
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS && !state.app_index);
    pf_launcher_set_registry(&state, PF_APPS_OFF, NULL);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_MODE);
}

/* Check actual glyphs and their positions, including spaces, against an independent text strip. */
static void label(int x, int y, const char *text, int scale, uint32_t ink, uint32_t background,
                  unsigned cells)
{
    static uint32_t strip[640 * 21];
    pf_surface expected = {strip, (int)cells * 6 * scale, 7 * scale, 640};
    CHECK(expected.width <= 640 - x);
    pf_clear(&expected, background);
    pf_text_draw_fit(&expected, 0, 0, text, scale, ink, cells);
    for (int j = 0; j < expected.height; ++j) {
        CHECK(!memcmp(&strip[j * 640], &pixels[(y + j) * 640 + x],
                      (size_t)expected.width * sizeof *strip));
    }
}

/* From Details on app.023 at slot 2, replace the index and check the visible bound row. */
static void test_bound_reload(void)
{
    static unsigned char replacement[8 + 5 * PF_REGISTRY_RECORD_SIZE];
    static const struct {
        unsigned count;
        unsigned first;
        const char *rename;
        unsigned expected_slot;
        const char *expected_title;
    } cases[] = {
        {4, 21, "New title", 2, "New title"}, /* Same slot, changed metadata. */
        {4, 21, NULL, 2, "Demo 023"},         /* Same slot, identical metadata. */
        {4, 22, NULL, 1, "Demo 023"},         /* Bound directory moves. */
        {4, 24, NULL, 0, NULL},               /* Bound directory is removed. */
        {3, 21, NULL, 2, "Demo 023"},         /* List shrinks around the bound entry. */
        {5, 21, NULL, 2, "Demo 023"}          /* List grows around the bound entry. */
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        open_apps(4, 21);
        pf_launcher_input(&state, PF_DOWN);
        pf_launcher_input(&state, PF_DOWN);
        pf_launcher_input(&state, PF_ACCEPT);
        CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
        CHECK(state.app_index == 2);
        CHECK(!strcmp(state.app_directory, "app.023"));

        size_t size = apps_seed(replacement, cases[i].count, cases[i].first);
        if (cases[i].rename) {
            strcpy((char *)replacement + 8 + 2 * PF_REGISTRY_RECORD_SIZE + 389, cases[i].rename);
        }
        pf_registry view;
        CHECK(pf_registry_open(&view, replacement, size) == PF_REGISTRY_OK);
        pf_launcher_set_registry(&state, PF_APPS_READY, &view);
        CHECK(state.registry.count == cases[i].count);
        const char *title = cases[i].expected_title;
        if (title) {
            CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
            CHECK(state.app_index == cases[i].expected_slot);
            CHECK(!strcmp(state.app_directory, "app.023"));
            pf_launcher_draw(&surface, &state);
            label(24, PF_LIST_TITLE_Y, title, 3, PF_COLOR_APPLICATIONS, PF_COLOR_BG, 32);
            pf_launcher_input(&state, PF_BACK);
        }
        CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
        CHECK(state.app_index == cases[i].expected_slot);
        const char *directory = title ? "app.023" : "app.024";
        const char *focused_title = title ? title : "Demo 024";
        expect_row(state.app_index, directory, focused_title);
        pf_launcher_draw(&surface, &state);
        label(34, pf_list_row_y(state.app_index) + 10, focused_title, 2,
              PF_COLOR_TEXT, PF_COLOR_FOCUS, 34);
    }
}

static void test_replacement(void)
{
    static unsigned char replacement[8 + 4 * PF_REGISTRY_RECORD_SIZE];
    open_apps(4, 21);
    pf_launcher_input(&state, PF_DOWN);
    pf_launcher_input(&state, PF_DOWN);
    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(!strcmp(state.app_directory, "app.023"));

    size_t size = apps_seed(replacement, 4, 22);
    strcpy((char *)replacement + 8 + PF_REGISTRY_RECORD_SIZE + 389, "Renamed app");
    reload_apps(replacement, size);
    expect_row(0, "app.022", "Demo 022");
    expect_row(1, "app.023", "Renamed app");
    expect_row(2, "app.024", "Demo 024");
    expect_row(3, "app.025", "Demo 025");
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
    CHECK(state.app_index == 1);
    pf_launcher_draw(&surface, &state);
    label(24, PF_LIST_TITLE_Y, "Renamed app", 3, PF_COLOR_APPLICATIONS, PF_COLOR_BG, 32);
    pf_launcher_input(&state, PF_BACK);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
    CHECK(state.app_index == 1);
    pf_launcher_draw(&surface, &state);
    label(34, pf_list_row_y(1) + 10, "Renamed app", 2, PF_COLOR_TEXT, PF_COLOR_FOCUS, 34);

    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(!strcmp(state.app_directory, "app.023"));
    reload_apps(bytes, apps_seed(bytes, 2, 24));
    expect_row(0, "app.024", "Demo 024");
    expect_row(1, "app.025", "Demo 025");
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
    CHECK(state.app_index == 0);
    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(!strcmp(state.app_directory, "app.024"));
}

static void test_browsing_shrink(void)
{
    static unsigned char replacement[8 + 3 * PF_REGISTRY_RECORD_SIZE];
    open_apps(4, 21);
    for (unsigned i = 0; i < 3; ++i) {
        pf_launcher_input(&state, PF_DOWN);
    }
    CHECK(state.app_index == 3);
    reload_apps(replacement, apps_seed(replacement, 2, 22));
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
    CHECK(state.app_index == 1);
    expect_row(state.app_index, "app.023", "Demo 023");
    expect_row(0, "app.022", "Demo 022");
    pf_launcher_draw(&surface, &state);
    label(34, pf_list_row_y(1) + 10, "Demo 023", 2, PF_COLOR_TEXT, PF_COLOR_FOCUS, 34);
    label(616 - 11 * 6, PF_LIST_HINT_Y, "PAGE 1 OF 1", 1, PF_COLOR_MUTED, PF_COLOR_BG, 11);

    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
    CHECK(!strcmp(state.app_directory, "app.023"));

    open_apps(4, 21);
    pf_launcher_input(&state, PF_DOWN);
    CHECK(state.app_index == 1);
    reload_apps(replacement, apps_seed(replacement, 3, 22));
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
    CHECK(state.app_index == 1);
    CHECK(state.registry.count == 3);
    expect_row(state.app_index, "app.023", "Demo 023");
    expect_row(0, "app.022", "Demo 022");
    expect_row(2, "app.024", "Demo 024");
    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
    CHECK(!strcmp(state.app_directory, "app.023"));
}

static void test_content(void)
{
    static const char *const reasons[] = {
        "MANIFEST VALID", "DISABLED BY MARKER", "INCOMPATIBLE ABI", "NEWER RUNTIME REQUIRED",
        "CANNOT READ MANIFEST", "MANIFEST TOO LARGE", "INVALID UTF-8", "DUPLICATE JSON KEY",
        "INVALID JSON", "WRONG FIELD TYPE", "REQUIRED FIELD MISSING", "UNKNOWN FIELD",
        "UNSUPPORTED MANIFEST VERSION", "INVALID APP ID", "INVALID VERSION", "LIMIT EXCEEDED",
        "UNSAFE PATH", "UNKNOWN REQUIRED CAPABILITY", "DIRECTORY AND ID DIFFER", "DUPLICATE APP ID",
        "DUPLICATE APP ID"
    };
    static const char *const states[] = {
        "OK", "DISABLED", "INCOMPATIBLE", "INVALID", "ID MISMATCH", "DUPLICATE"
    };
    static const char *const caps[] = {
        "DISPLAY", "INPUT", "AUDIO", "STORAGE.APP_DATA", "STORAGE.READONLY", "POWER.BATTERY",
        "POWER.BACKLIGHT", "USB.HOST", "NETWORK.CLIENT"
    };
    open_apps(21, 0);
    for (unsigned i = 0; i < 21; ++i) {
        pf_registry_entry row;
        CHECK(pf_registry_get(&state.registry, i, &row));
        const char *summary = states[row.state];
        const char *name = row.state == PF_APP_INVALID ? row.directory : row.name;
        state.app_index = i;
        pf_launcher_draw(&surface, &state);
        int y = pf_list_row_y(i % 7) + 10;
        label(34, y, name, 2, PF_COLOR_TEXT, PF_COLOR_FOCUS, 34);
        label(604 - 12 * (int)strlen(summary), y, summary, 2, PF_COLOR_MUTED,
              PF_COLOR_FOCUS, (unsigned)strlen(summary));
        pf_launcher_input(&state, PF_ACCEPT);
        pf_launcher_draw(&surface, &state);
        label(24, PF_LIST_TITLE_Y, name, 3, PF_COLOR_APPLICATIONS, PF_COLOR_BG, 32);
        label(180, 114, *row.id ? row.id : "UNKNOWN", 2, PF_COLOR_TEXT, PF_COLOR_BG, 35);
        label(180, 142, *row.version ? row.version : "UNKNOWN", 2, PF_COLOR_TEXT, PF_COLOR_BG, 35);
        label(180, 170, *row.entrypoint ? row.entrypoint : "UNKNOWN", 2, PF_COLOR_TEXT,
              PF_COLOR_BG, 35);
        label(180, 198, summary, 2, PF_COLOR_TEXT, PF_COLOR_BG, 35);
        label(34, 225, reasons[i], 2, PF_COLOR_MUTED, PF_COLOR_BG, 46);
        if (!i) {
            for (unsigned bit = 0; bit < 9; ++bit) {
                label(24 + (bit % 3) * 200, 281 + (bit / 3) * 26, caps[bit], 2,
                      PF_COLOR_TEXT, PF_COLOR_BG, 16);
            }
        } else {
            const char *cap = row.state == PF_APP_INVALID ? "UNKNOWN" : "INPUT";
            label(24, 281, cap, 2, PF_COLOR_TEXT, PF_COLOR_BG, 16);
        }
        label(34, 382, "LAUNCH", 2, PF_COLOR_MUTED, PF_COLOR_FOCUS, 6);
        const char *why = "APP LAUNCH NOT IMPLEMENTED";
        unsigned cells = (unsigned)strlen(why);
        label(604 - 6 * (int)cells, 386, why, 1, PF_COLOR_MUTED, PF_COLOR_FOCUS, cells);
        label(616 - 6 * (int)cells, 450, why, 1, PF_COLOR_MUTED, PF_COLOR_BG, cells);
        CHECK(pixels[453 * 640 + 26] == PF_COLOR_BORDER);
        pf_launcher_input(&state, PF_BACK);
        CHECK(state.app_index == i);
    }
}

static unsigned test_errors(const char *fixtures)
{
    static const pf_apps_status statuses[] = {
        PF_APPS_UNAVAILABLE, PF_APPS_INVALID, PF_APPS_VERSION
    };
    static const char *const messages[] = {
        "APP INDEX UNAVAILABLE", "INVALID APP INDEX", "UNSUPPORTED APP INDEX VERSION"
    };
    open_apps(2, 0);
    for (unsigned i = 0; i < 3; ++i) {
        pf_launcher_set_registry(&state, statuses[i], NULL);
        pf_launcher_draw(&surface, &state);
        label(34, 144, messages[i], 2, PF_COLOR_TEXT, PF_COLOR_BG, 46);
        for (unsigned a = 0; a < PF_ACTION_COUNT; ++a) {
            pf_launcher trial = state;
            pf_launcher_input(&trial, (pf_action)a);
            CHECK(pf_launcher_screen(&trial) == (a == PF_BACK ? PF_SCREEN_HOME :
                                                 PF_SCREEN_APPS_ERROR));
        }
    }
    unsigned seed = 73;
    static unsigned char golden[PF_REGISTRY_MAX_BYTES + 1];
    char path[512];
    int length = snprintf(path, sizeof path, "%s/registry/golden.pfa", fixtures);
    CHECK(length > 0 && (size_t)length < sizeof path);
    pf_desktop_attach_apps(&state, path, golden);
    CHECK(state.apps_status == PF_APPS_READY && state.registry.count == 2);
    size_t size = 8 + state.registry.count * PF_REGISTRY_RECORD_SIZE;
    pf_launcher_set_registry(&state, PF_APPS_OFF, NULL);
    memcpy(bytes, golden, size);
    unsigned char seen[8 + 2 * PF_REGISTRY_RECORD_SIZE] = {0};
    unsigned distinct = 0;
    for (unsigned n = 0; n < 128; ++n) {
        seed = 1664525u * seed + 1013904223u;
        size_t pos = 8 + (n % 2) * PF_REGISTRY_RECORD_SIZE + 20 + seed % 200;
        if (!seen[pos]) {
            seen[pos] = 1;
            ++distinct;
        }
        bytes[pos] = 255;
        pf_registry view;
        CHECK(pf_registry_open(&view, bytes, size) == PF_REGISTRY_INVALID);
        pf_launcher_set_registry(&state, PF_APPS_INVALID, &view);
        pf_launcher_input(&state, PF_ACCEPT);
        CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS_ERROR);
        pf_launcher_draw(&surface, &state);
        label(34, 144, messages[1], 2, PF_COLOR_TEXT, PF_COLOR_BG, 46);
        bytes[pos] = golden[pos];
    }
    CHECK(distinct == 94);
    return distinct;
}

static void test_bounds(void)
{
    const size_t widths[] = {32, 33, 34, 35, 36, 128};
    for (unsigned w = 0; w < sizeof widths / sizeof *widths; ++w) {
        size_t size = apps_seed(bytes, 1, 21);
        size_t width = widths[w];
        unsigned char *r = bytes + 8;
        r[2] = 0;
        memset(r + 389, 'N', width);
        memset(r + 583, 'p', width);
        r[583 + width] = 0;
        pf_registry view;
        CHECK(pf_registry_open(&view, bytes, size) == PF_REGISTRY_OK);
        state = (pf_launcher){.selected = 1, .opened = 1, .app_index = UINT32_MAX};
        pf_launcher_set_registry(&state, PF_APPS_READY, &view);
        pf_launcher_draw(&surface, &state);
        label(34, 130, (const char *)r + 389, 2, PF_COLOR_TEXT, PF_COLOR_FOCUS, 34);
        pf_launcher_input(&state, PF_ACCEPT);
        pf_launcher_draw(&surface, &state);
        label(24, 82, (const char *)r + 389, 3, PF_COLOR_APPLICATIONS, PF_COLOR_BG, 32);
        label(180, 170, (const char *)r + 583, 2, PF_COLOR_TEXT, PF_COLOR_BG, 35);
        label(24, 281, "NONE", 2, PF_COLOR_TEXT, PF_COLOR_BG, 16);
        pf_launcher_set_registry(&state, PF_APPS_OFF, NULL);
    }

    size_t size = apps_seed(bytes, 2, 4);
    unsigned char *directory = bytes + 8 + PF_REGISTRY_RECORD_SIZE + 4;
    memset(directory, 255, 255);
    pf_registry view;
    CHECK(pf_registry_open(&view, bytes, size) == PF_REGISTRY_OK);
    state = (pf_launcher){.opened = 1, .selected = 1, .app_index = 1};
    pf_launcher_set_registry(&state, PF_APPS_READY, &view);
    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(strlen(state.app_directory) == 255);
    CHECK(!strcmp(state.app_directory, (char *)directory));
    pf_launcher_input(&state, PF_BACK);
    CHECK(state.app_index == 1);

    pf_launcher_input(&state, PF_ACCEPT);
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS);
    static unsigned char replacement[8 + 2 * PF_REGISTRY_RECORD_SIZE];
    size = apps_seed(replacement, 2, 21);
    unsigned char *second = replacement + 8 + PF_REGISTRY_RECORD_SIZE;
    second[0] = PF_APP_ID_MISMATCH;
    second[1] = PF_REASON_ID_MISMATCH;
    memcpy(second + 4, directory, 255);
    second[4 + 254] = 254;
    reload_apps(replacement, size);
    expect_row(0, "app.021", "Demo 021");
    expect_row(1, (const char *)second + 4, "Demo 022");
    CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS);
    CHECK(state.app_index == 0);
    pf_launcher_set_registry(&state, PF_APPS_OFF, NULL);
    directory[255] = 255;
    CHECK(pf_registry_open(&view, bytes, size) == PF_REGISTRY_INVALID);

    size = apps_seed(bytes, 2, 0);
    for (unsigned i = 0; i < 2; ++i) {
        unsigned char *name = bytes + 8 + i * PF_REGISTRY_RECORD_SIZE + 389;
        memset(name, 'N', 129);
        CHECK(pf_registry_open(&view, bytes, size) == PF_REGISTRY_INVALID);
        name[128] = 0;
    }
}

static void test_attachment(void)
{
    pf_launcher_set_registry(NULL, PF_APPS_READY, NULL);
    const pf_registry closed = {0};
    const pf_apps_status statuses[] = {PF_APPS_READY, PF_APPS_READY, (pf_apps_status)99};
    for (unsigned i = 0; i < 3; ++i) {
        open_apps(1, 21);
        pf_launcher_input(&state, PF_ACCEPT);
        pf_launcher_set_registry(&state, statuses[i], i ? &closed : NULL);
        CHECK(state.apps_status == PF_APPS_INVALID);
        CHECK(pf_launcher_screen(&state) == PF_SCREEN_APPS_ERROR);
        pf_launcher_draw(&surface, &state);
        pf_launcher_input(&state, PF_ACCEPT);
        CHECK(!state.registry.count && !state.registry.data);
        pf_launcher_input(&state, PF_BACK);
        CHECK(pf_launcher_screen(&state) == PF_SCREEN_HOME && state.selected == 1);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2 || !*argv[1]) {
        return 2;
    }
    test_navigation();
    test_identity();
    test_bound_reload();
    test_replacement();
    test_browsing_shrink();
    test_content();
    unsigned distinct = test_errors(argv[1]);
    test_bounds();
    test_attachment();
    printf("apps-list: %u checks, 27/27 screen/events, 20 reasons, "
           "128 corruption attempts, %u distinct malformed indexes\n", checks, distinct);
    return 0;
}
