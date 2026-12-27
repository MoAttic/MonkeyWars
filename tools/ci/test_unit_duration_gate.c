/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The duration gate over a faked ctest and faked processor times, so no test runs and no time is
 * measured. The Host_Spawn, Host_Reap and Host_ChildrenMs linked here answer for ctest. Takes a
 * work folder. */
#include "tool_test.h"

#define main unit_duration_gate_main
#include "unit_duration_gate.c"
#undef main

/** One run of a test: its processor time, its exit status and its wall time, NULL for no result. */
typedef struct {
    long cpu;
    int status;
    const char *wall;
} Run;

static const char *listing;
static const Run *runs;
static int runs_left;
static int last_status;
static long spent_ms;
static const char *wanted_pattern;

static const char *after(char *const arguments[], const char *flag) {
    for (int at = 0; arguments[at] != NULL; at++)
        if (strcmp(arguments[at], flag) == 0)
            return arguments[at + 1] != NULL ? arguments[at + 1] : "";
    return NULL;
}

long Host_ChildrenMs(void) {
    return spent_ms;
}

long Host_Spawn(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "ctest") == 0 &&
                   strcmp(after(arguments, "--test-dir"), "build") == 0,
               "ctest runs on the build folder");
    last_status = 0;
    if (after(arguments, "-L") != NULL) {
        Test_Check(after(arguments, "-N") != NULL &&
                       strcmp(after(arguments, "-L"), "^(unit|install)$") == 0,
                   "the unit and install tests are listed");
        Test_Check(fputs(listing, out) >= 0 && fflush(out) == 0, "the listing is written");
        return 1;
    }
    const char *pattern = after(arguments, "-R");
    Test_Check(pattern != NULL && strcmp(pattern, wanted_pattern) == 0, "one test is named");
    if (after(arguments, "-N") != NULL) {
        spent_ms += 10;
        return 1;
    }
    Test_Check(runs_left > 0, "the gate asks for no more runs than given");
    const Run *now = runs++;
    runs_left--;
    spent_ms += now->cpu;
    last_status = now->status;
    Test_Check(fputs("the log of the run\n", out) >= 0, "the log is written");
    if (now->wall != NULL) {
        char result[128];
        Test_Check(snprintf(result, sizeof result, "<testcase name=\"a\" time=\"%s\">\n",
                            now->wall) > 0,
                   "a result line");
        tool_test_text(after(arguments, "--output-junit"), result);
    }
    return 1;
}

int Host_Reap(long process) {
    Test_Check(process == 1, "the started program is reaped");
    return last_status;
}

/** Runs the gate over the runs, and checks its status, a part of what it says and that every run
 * was asked for. */
static void expect_gate(const Run *given, int count, const char *exceptions, int status,
                        const char *text) {
    runs = given;
    runs_left = count;
    char *argv[] = {"unit_duration_gate", "build", NULL, NULL};
    int argc = 2;
    if (exceptions != NULL) {
        tool_test_text("list", exceptions);
        argv[argc++] = "list";
    }
    const int kept = dup(fileno(stdout));
    Test_Check(fflush(stdout) == 0 && kept >= 0, "the output is kept");
    FILE *file = fopen("out", "w+");
    Test_Check(file != NULL && dup2(fileno(file), fileno(stdout)) >= 0, "the output is taken");
    int got = 0;
    const char *errors = tool_test_errors(unit_duration_gate_main, argc, argv, "errors", &got);
    Test_Check(fflush(stdout) == 0 && dup2(kept, fileno(stdout)) >= 0 && close(kept) == 0,
               "the output is back");
    static char out[8192];
    Test_Check(fseek(file, 0, SEEK_SET) == 0, "the output is read");
    out[fread(out, 1, sizeof out - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, "the output closes");
    Test_Check(got == status, text);
    Test_Check(strstr(out, text) != NULL || strstr(errors, text) != NULL, text);
    Test_Check(runs_left == 0, text);
}

#define GATE(exceptions, status, text, ...)                                                        \
    do {                                                                                           \
        static const Run given[] = {__VA_ARGS__};                                                  \
        expect_gate(given, (int)(sizeof given / sizeof *given), exceptions, status, text);         \
    } while (0)

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");

    listing = "Test project x\n  Test  #1: a\n  Test  #2: off (Disabled)\n\nTotal Tests: 2\n";
    wanted_pattern = "^a$";
    GATE(NULL, 0, "ok, 1 tests, 0 excepted", {110, 0, "0.05"});
    GATE(NULL, 1, "FAIL a: 101 ms of CPU alone, the limit is 100 ms", {111, 0, "0.05"},
         {111, 0, "0.05"}, {111, 0, "0.05"});
    GATE(NULL, 0, "ok, 1 tests", {150, 0, "0.05"}, {150, 0, "0.05"}, {90, 0, "0.05"});
    GATE(NULL, 0, "hint: a took 500 ms of wall time with 20 ms of CPU", {30, 0, "0.5"});
    GATE(NULL, 1, "FAIL a: the test itself failed", {30, 1, "0.05"});
    GATE(NULL, 1, "the log of the run", {30, 1, "0.05"});
    GATE(NULL, 1, "its run reported no result: a", {30, 0, NULL});
    GATE("a # slow harness\n", 0, "ok, 1 tests, 1 excepted", {500, 0, "0.5"});
    GATE("a\n", 1, "FAIL a is within 100 ms, remove it", {30, 0, "0.05"}, {30, 0, "0.05"},
         {30, 0, "0.05"});

    static const Run none[1] = {{0, 0, NULL}};
    expect_gate(none, 0, "gone\n", 1, "name no such test: gone");
    expect_gate(none, 0, "a\na\n", 1, "not one test name a line, each once");
    expect_gate(none, 0, "a b\n", 1, "not one test name a line, each once");
    listing = "Total Tests: 0\n";
    expect_gate(none, 0, NULL, 1, "no unit or install test");

    /* A name is matched as text, not as a pattern. */
    listing = "  Test #12: a.b(c)\n";
    wanted_pattern = "^a\\.b\\(c\\)$";
    GATE(NULL, 0, "ok, 1 tests", {20, 0, "0.01"});
    return 0;
}
