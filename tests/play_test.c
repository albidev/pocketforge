#include "pf_play.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    CHECK(!play.request.argv && !play.request.envp && !play.request.cwd && !play.request.executable);
    CHECK(pf_play_build(&map, 0, span("/emu"), span("/rom"), span("game"), NULL, &play)
          == PF_EMULATOR_INVALID);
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

int main(int argc, char **argv)
{
    CHECK(argc == 2 && argv[1][0]);
    test_plan();
    test_outcomes();
    printf("play-test: %u checks, 72 status/result pairs\n", checks);
    return 0;
}
