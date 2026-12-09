#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "pf_app.h"
#include "pf_widgets.h"
#include "pf_text.h"
#include "../apps/sample/sample.h"
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

typedef struct {
    pf_app_runner *runner;
    char trace[8];
    size_t length;
    pf_action action;
    int exit_value;
} probe;

static const pf_action accept = PF_ACCEPT;
static const pf_action unknown = (pf_action)PF_ACTION_COUNT;

static const pf_app_backend test_backend;

static void record(probe *p, char event)
{
    pf_app_runner *r = p->runner;
    pf_app_runner before = *r;
    size_t length = p->length;
    pf_action action = p->action;
    int exit_value = p->exit_value;
    const pf_action *events[] = {NULL, &accept, &unknown};
    CHECK(pf_app_run(r, &test_backend, p) == PF_APP_RUN_BUSY);
    for (size_t i = 0; i < 3; ++i) {
        CHECK(pf_app_frame(r, events[i]) == PF_APP_FRAME_BUSY);
        CHECK(r->phase == PF_APP_DISPATCHING);
        CHECK(r->state == before.state);
        CHECK(r->surface == before.surface);
        CHECK(r->app == before.app);
        CHECK(p->length == length && p->action == action && p->exit_value == exit_value);
    }
    CHECK(p->length + 1 < sizeof p->trace);
    p->trace[p->length++] = event;
    p->trace[p->length] = '\0';
}

static void init(void *state)
{
    record(state, 'I');
}

static void handle(void *state, pf_action action)
{
    probe *p = state;
    p->action = action;
    record(p, 'A');
}

static int exiting(void *state)
{
    probe *p = state;
    record(p, 'E');
    return p->exit_value;
}

static void draw(void *state, pf_surface *surface)
{
    probe *p = state;
    CHECK(surface == p->runner->surface);
    ++surface->pixels[0];
    record(p, 'D');
}

static void expect_trace(probe *p, const char *expected)
{
    CHECK(strcmp(p->trace, expected) == 0);
    p->length = 0;
    p->trace[0] = '\0';
}

static void test_lifecycle(int exit_value, int exit_on_init)
{
    static const pf_app callbacks = {init, handle, draw, exiting};
    uint32_t pixel = 0;
    pf_surface surface = {&pixel, 1, 1, 1};
    probe p = {0};
    pf_app_runner runner = {&callbacks, &p, &surface, PF_APP_NEW};
    p.runner = &runner;
    CHECK(pf_app_frame(&runner, &accept) == PF_APP_FRAME_INVALID);
    CHECK(pf_app_frame(&runner, &unknown) == PF_APP_FRAME_INVALID);
    expect_trace(&p, "");
    if (exit_on_init) {
        p.exit_value = exit_value;
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_FRAME_EXITED);
        expect_trace(&p, "IE");
        CHECK(pixel == 0);
    } else {
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_FRAME_DRAWN);
        expect_trace(&p, "IED");
        CHECK(pixel == 1);
        CHECK(pf_app_frame(&runner, NULL) == PF_APP_FRAME_INVALID);
        CHECK(pf_app_frame(&runner, &unknown) == PF_APP_FRAME_INVALID);
        expect_trace(&p, "");
        for (unsigned i = 0; i < PF_ACTION_COUNT; ++i) {
            pf_action action = (pf_action)i;
            CHECK(pf_app_frame(&runner, &action) == PF_APP_FRAME_DRAWN);
            expect_trace(&p, "AED");
            CHECK(p.action == action);
        }
        p.exit_value = exit_value;
        CHECK(pf_app_frame(&runner, &accept) == PF_APP_FRAME_EXITED);
        expect_trace(&p, "AE");
        CHECK(pixel == 1 + PF_ACTION_COUNT);
    }
    CHECK(pf_app_frame(&runner, NULL) == PF_APP_FRAME_EXITED);
    CHECK(pf_app_frame(&runner, &accept) == PF_APP_FRAME_EXITED);
    CHECK(pf_app_frame(&runner, &unknown) == PF_APP_FRAME_EXITED);
    expect_trace(&p, "");
    CHECK(runner.phase == PF_APP_STOPPED);
    CHECK(runner.app == &callbacks);
    CHECK(runner.surface == &surface);
    CHECK(runner.state == &p);
}

static void test_rebind(void)
{
    static const pf_app callbacks = {init, handle, draw, exiting};
    static const pf_action invalid[] = {
        (pf_action)-1, (pf_action)(PF_ACTION_COUNT + 1), (pf_action)(UINT_MAX - 1)
    };
    pf_app_runner r = {0};
    uint32_t pixels[2] = {0};
    for (unsigned session = 0; session < 2; ++session) {
        probe p = {0};
        pf_surface surface = {&pixels[session], 1, 1, 1};
        r.app = &callbacks;
        r.surface = &surface;
        r.state = &p;
        p.runner = &r;
        CHECK(pf_app_frame(&r, NULL) == PF_APP_FRAME_DRAWN);
        expect_trace(&p, "IED");
        for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
            CHECK(pf_app_frame(&r, &invalid[i]) == PF_APP_FRAME_INVALID);
            CHECK(r.phase == PF_APP_RUNNING && pixels[session] == 1);
            CHECK(r.app == &callbacks && r.state == &p && r.surface == &surface);
            expect_trace(&p, "");
        }
        p.exit_value = 1;
        CHECK(pf_app_frame(&r, &accept) == PF_APP_FRAME_EXITED);
        expect_trace(&p, "AE");
        CHECK(r.phase == PF_APP_STOPPED);
        r = (pf_app_runner){0};
    }
    CHECK(pixels[0] == 1 && pixels[1] == 1);
}

typedef struct {
    probe *p;
    unsigned limit;
    unsigned polls;
    unsigned presents;
    pf_app_input last_input;
    pf_action action;
    int present_error;
    int exit_on_action;
    pf_action sent_action;
    const pf_action *sequence;
} backend_probe;

static int present(void *context, const pf_surface *surface)
{
    backend_probe *b = context;
    expect_trace(b->p, b->presents ? "AED" : "IED");
    if (b->presents) {
        CHECK(b->p->action == b->sent_action);
    }
    CHECK(surface == b->p->runner->surface);
    CHECK(surface->pixels[0] == b->presents + 1);
    record(b->p, 'P');
    ++b->presents;
    return b->presents > b->limit ? b->present_error : 0;
}

static pf_app_input next_action(void *context, pf_action *action)
{
    backend_probe *b = context;
    expect_trace(b->p, "P");
    record(b->p, 'N');
    expect_trace(b->p, "N");
    CHECK(b->polls == b->presents - 1);
    CHECK(b->polls <= b->limit);
    ++b->polls;
    if (b->sequence && b->polls <= b->limit) {
        *action = b->sequence[b->polls - 1];
    } else {
        *action = b->polls < b->limit ? (pf_action)(b->polls % PF_ACTION_COUNT) : b->action;
    }
    b->sent_action = *action;
    if (b->polls <= b->limit) {
        return PF_APP_INPUT_ACTION;
    }
    b->p->exit_value = b->exit_on_action;
    return b->last_input;
}

static const pf_app_backend test_backend = {next_action, present};

typedef struct {
    unsigned limit;
    pf_app_input last;
    pf_action action;
    int exit_init;
    int exit_action;
    int error;
    pf_app_run_result result;
    unsigned presents;
    unsigned polls;
    const char *trace;
} run_case;

static uint32_t check_run(const run_case *c, const pf_action *sequence)
{
    static const pf_app callbacks = {init, handle, draw, exiting};
    uint32_t pixel = 0;
    pf_surface surface = {&pixel, 1, 1, 1};
    probe p = {0};
    pf_app_runner r = {&callbacks, &p, &surface, PF_APP_NEW};
    p.runner = &r;
    p.exit_value = c->exit_init;
    backend_probe b = {&p, c->limit, 0, 0, c->last, c->action,
                       c->error, c->exit_action, PF_UP, sequence};
    CHECK(pf_app_run(&r, &test_backend, &b) == c->result);
    CHECK(b.presents == c->presents);
    CHECK(b.polls == c->polls);
    expect_trace(&p, c->trace);
    CHECK(r.phase == PF_APP_STOPPED);
    CHECK(pf_app_run(&r, &test_backend, &b) == PF_APP_RUN_EXITED);
    CHECK(pf_app_frame(&r, &accept) == PF_APP_FRAME_EXITED);
    CHECK(r.app == &callbacks && r.state == &p && r.surface == &surface);
    if (c->limit || c->exit_action) {
        CHECK(p.action == c->action);
    }
    r.phase = PF_APP_RUNNING;
    CHECK(pf_app_run(&r, &test_backend, &b) == PF_APP_RUN_INVALID);
    CHECK(r.phase == PF_APP_RUNNING);
    CHECK(b.presents == c->presents && b.polls == c->polls);
    expect_trace(&p, "");
    return pf_surface_hash(&surface);
}

static void test_run(void)
{
    static const run_case cases[] = {
        {0, PF_APP_INPUT_END, PF_UP, 0, 0, 0, PF_APP_RUN_INPUT_END, 1, 1, ""},
        {1, PF_APP_INPUT_END, PF_UP, 0, 0, 0, PF_APP_RUN_INPUT_END, 2, 2, ""},
        {4, PF_APP_INPUT_END, PF_UP, 0, 0, 0, PF_APP_RUN_INPUT_END, 5, 5, ""},
        {0, PF_APP_INPUT_ACTION, PF_DOWN, 1, 0, 0, PF_APP_RUN_EXITED, 0, 0, "IE"},
        {2, PF_APP_INPUT_ACTION, PF_DOWN, 0, 1, 0, PF_APP_RUN_EXITED, 3, 3, "AE"},
        {0, PF_APP_INPUT_END, PF_UP, 0, 0, -1, PF_APP_RUN_PRESENT_ERROR, 1, 0, "P"},
        {1, PF_APP_INPUT_END, PF_UP, 0, 0, 2, PF_APP_RUN_PRESENT_ERROR, 2, 1, "P"},
        {0, PF_APP_INPUT_ERROR, PF_UP, 0, 0, 0, PF_APP_RUN_INPUT_ERROR, 1, 1, ""},
        {1, (pf_app_input)99, PF_UP, 0, 0, 0, PF_APP_RUN_INPUT_ERROR, 2, 2, ""},
        {0, PF_APP_INPUT_ACTION, PF_ACTION_COUNT, 0, 0, 0, PF_APP_RUN_INVALID, 1, 1, ""}
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        check_run(&cases[i], NULL);
    }
}

static void test_continuing_actions(void)
{
    static const char tokens[PF_ACTION_COUNT] = {
        [PF_UP] = 'U', [PF_DOWN] = 'D', [PF_LEFT] = 'L', [PF_RIGHT] = 'R',
        [PF_ACCEPT] = 'A', [PF_BACK] = 'B', [PF_SEARCH] = 'Y',
        [PF_PAGE_PREV] = '<', [PF_PAGE_NEXT] = '>'
    };
    char delivered[PF_ACTION_COUNT + 1] = {0};
    for (unsigned i = 0; i < PF_ACTION_COUNT; ++i) {
        run_case c = {1, PF_APP_INPUT_END, (pf_action)i, 0, 0, 0, PF_APP_RUN_INPUT_END, 2, 2, ""};
        /* Init and the handled action each draw once on the one-pixel surface. */
        CHECK(check_run(&c, NULL) == UINT32_C(0xebee7337));
        delivered[i] = tokens[i];
    }
    CHECK(strcmp(delivered, "UDLRABY<>") == 0);
    printf("sample continuing actions: %s (9/9)\n", delivered);
}

static void test_long_runs(void)
{
    static const pf_action tokens[] = {
        PF_UP, PF_LEFT, PF_DOWN, PF_RIGHT, PF_SEARCH, PF_ACCEPT, PF_PAGE_PREV, PF_PAGE_NEXT
    };
    enum { radix = sizeof tokens / sizeof tokens[0], polls = 35 };
    pf_action sequences[2][polls];
    _Static_assert(polls == 35 && polls <= radix * radix, "expected 35 distinguishable polls");

    /* Each poll index has a unique pair of base-radix digits. Send one digit per run. */
    for (unsigned i = 0; i < polls; ++i) {
        sequences[0][i] = tokens[i % radix];
        sequences[1][i] = tokens[i / radix];
    }
    unsigned pairs = 0;
    for (unsigned b = 1; b < polls; ++b) {
        for (unsigned a = 0; a < b; ++a) {
            CHECK(sequences[0][a] != sequences[0][b] || sequences[1][a] != sequences[1][b]);
            ++pairs;
        }
    }
    static const pf_action last[] = {PF_DOWN, PF_SEARCH};
    for (unsigned i = 0; i < 2; ++i) {
        run_case c = {polls, PF_APP_INPUT_END, last[i], 0, 0, 0, PF_APP_RUN_INPUT_END, 36, 36, ""};
        check_run(&c, sequences[i]);
    }
    printf("sample replay: %u poll pairs distinguished in two 35-action runs\n", pairs);
}

static void test_scoreboard(void)
{
    static const unsigned expected[] = {0, 2, 0, 2, 1, 1, 1, 0, 2, 1};
    CHECK(sizeof expected / sizeof expected[0] == PF_ACTION_COUNT + 1);
    for (unsigned i = 0; i <= PF_ACTION_COUNT; ++i) {
        sample_state state = {2, {5, 6, 7}, 1};
        sample_app.init(&state);
        CHECK(state.selected == 0);
        CHECK(!sample_app.exit_requested(&state));
        state.selected = 1;
        sample_app.handle(&state, (pf_action)i);
        CHECK(state.selected == expected[i]);
        CHECK(state.scores[0] == 0);
        CHECK(state.scores[1] == (i == PF_ACCEPT));
        CHECK(state.scores[2] == 0);
        CHECK(sample_app.exit_requested(&state) == (i == PF_BACK));
    }
    sample_state state;
    sample_app.init(&state);
    state.scores[0] = UINT32_MAX - 1;
    sample_app.handle(&state, PF_ACCEPT);
    CHECK(state.scores[0] == UINT32_MAX);
    sample_app.handle(&state, PF_ACCEPT);
    CHECK(state.scores[0] == UINT32_MAX);
}

static void test_full_score_draw(void)
{
    static uint32_t pixels[PF_SCREEN_W * PF_SCREEN_H];
    static uint32_t expected_pixels[PF_SCREEN_W * PF_SCREEN_H];
    pf_surface surface = {pixels, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    pf_surface expected = {expected_pixels, PF_SCREEN_W, PF_SCREEN_H, PF_SCREEN_W};
    sample_state state = {2, {0, 0, UINT32_MAX}, 0};
    sample_app.draw(&state, &surface);
    pf_clear(&expected, PF_COLOR_BG);
    pf_text_draw(&expected, PF_MARGIN, PF_LIST_HINT_Y,
                 "UP DOWN  SELECT PLAYER    LEFT RIGHT  FIRST / LAST", 1, PF_COLOR_MUTED);
    for (int row = PF_LIST_HINT_Y; row < PF_LIST_HINT_Y + 7; ++row) {
        for (int x = 0; x < PF_SCREEN_W; ++x) {
            unsigned offset = (unsigned)(row * PF_SCREEN_W + x);
            CHECK(pixels[offset] == expected_pixels[offset]);
        }
    }
    int y = pf_list_row(&expected, 2, 1);
    pf_text_draw_right(&expected, 604, y + 12, "4294967295", 2, PF_COLOR_TEXT);
    for (int row = y; row < y + PF_LIST_ROW_H; ++row) {
        for (int x = 440; x < PF_SCREEN_W; ++x) {
            unsigned offset = (unsigned)(row * PF_SCREEN_W + x);
            CHECK(pixels[offset] == expected_pixels[offset]);
        }
    }
    pf_footer_actions(&expected, "ADD POINT", 0, PF_COLOR_APPLICATIONS, "EXIT", "SCORE FULL");
    for (int i = PF_FOOTER_RULE_Y * PF_SCREEN_W; i < PF_SCREEN_W * PF_SCREEN_H; ++i) {
        CHECK(pixels[i] == expected_pixels[i]);
    }
}

/* Compare the runner's stdout byte for byte, including the final newline. */
static void test_golden_frames(const char *fixture_dir)
{
    unsigned char expected[1025];
    struct stat st;
    CHECK(chdir(fixture_dir) == 0);
    int fd = open("frames.txt", O_RDONLY | O_NONBLOCK);
    CHECK(fd >= 0);
    CHECK(fstat(fd, &st) == 0 && S_ISREG(st.st_mode));
    FILE *golden = fdopen(fd, "rb");
    CHECK(golden != NULL);
    size_t bytes = fread(expected, 1, sizeof expected, golden);
    CHECK(!ferror(golden) && bytes > 0 && bytes < sizeof expected);
    CHECK(fclose(golden) == 0);
    unsigned frames = 0;
    for (size_t i = 0; i < bytes; ++i) {
        CHECK(getchar() == expected[i]);
        frames += expected[i] == '\n';
    }
    CHECK(getchar() == EOF && !ferror(stdin));
    printf("sample golden: %u frames\n", frames);
}

int main(int argc, char **argv)
{
    test_rebind();
    test_run();
    test_continuing_actions();
    test_long_runs();
    const int exits[] = {1, -1, 2};
    for (size_t i = 0; i < sizeof exits / sizeof exits[0]; ++i) {
        test_lifecycle(exits[i], 0);
        test_lifecycle(exits[i], 1);
    }
    test_scoreboard();
    test_full_score_draw();
    CHECK(argc == 2);
    test_golden_frames(argv[1]);
    puts("sample lifecycle: 12/12 phase/events, 9 actions, 6 exit scenarios");
    return 0;
}
