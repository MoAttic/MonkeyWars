/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tidy_gate over a written tree. The Host_Run, Host_Start and Host_Wait linked here answer for git
 * and clang-tidy, so no program runs. The fake clang-tidy logs the unit it was given and prints as
 * many findings as the case asks for that unit. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#define main tidy_gate_main
#include "tidy_gate.c"
#undef main

enum { MOST_RAN = 16 };

static char root[PATH_ROOM];
static char ran[MOST_RAN][128];
static int ran_count;
static int running;
static int most_running;
/* What the fake git answers: the changed paths, each ended by a newline, and whether the config of
 * the gate changed. */
static const char *changed = "";
static const char *config_changed = "";
/* The findings of one unit. */
static const char *finding_unit = "";
static int finding_count;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "diff") == 0,
               "git names the changes");
    if (strcmp(arguments[2], "-z") != 0) {
        Test_Check(strcmp(arguments[6], ".clang-tidy") == 0 &&
                       strcmp(arguments[7], "tools/ci/tidy_gate.c") == 0,
                   "the config and the gate are watched");
        return fputs(config_changed, out) >= 0 && fflush(out) == 0;
    }
    Test_Check(strcmp(arguments[5], "--diff-filter=d") == 0, "deleted files are left out");
    for (const char *at = changed; *at != '\0'; at++)
        (void)fputc(*at == '\n' ? '\0' : *at, out);
    return fflush(out) == 0;
}

/** True for a unit the fake launcher knows, which it leaves out. */
static bool stored(char *const arguments[], const char *unit) {
    if (strcmp(arguments[0], "a launcher") != 0)
        return false;
    Test_Check(strcmp(arguments[1], "first") == 0 && strcmp(arguments[2], "--tally") == 0,
               "the launcher takes its words and a tally");
    FILE *tally = fopen(arguments[3], "a");
    const bool known = strcmp(unit, "code/a/a.c") == 0;
    Test_Check(tally != nullptr && fputs(known ? "stored\n" : "ran\n", tally) >= 0 &&
                   fclose(tally) == 0,
               "the tally is written");
    return known;
}

bool Host_Start(char *const arguments[], FILE *out) {
    int last = 0;
    while (arguments[last + 1] != nullptr)
        last++;
    const char *unit = arguments[last];
    Test_Check(strcmp(arguments[last - 1], "--quiet") == 0 &&
                   strcmp(arguments[last - 3], "-p") == 0,
               "the unit is checked against the database");
    running++;
    most_running = running > most_running ? running : most_running;
    if (stored(arguments, unit))
        return true;
    Test_Check(ran_count < MOST_RAN, "the log has room");
    Test_Check(Com_Format(ran[ran_count++], sizeof ran[0], "%s", unit), "the text fits its buffer");
    for (int i = 1; strcmp(unit, finding_unit) == 0 && i <= finding_count; i++)
        (void)fprintf(out, "%s/%s:%d:1: warning: a finding [bugprone-fake]\n", root, unit, i);
    return fflush(out) == 0;
}

bool Host_Wait(void) {
    return running-- > 0;
}

/* What the last run of the gate printed. */
static char printed[4096];

static int gate_printing(int argc, char **argv) {
    int status = 0;
    tool_test_capture(tidy_gate_main, argc, argv, "printed", stdout, printed, sizeof printed,
                      &status);
    return status;
}

static const char *gate_run(const char *base, int *status) {
    char *argv[] = {(char *)"tidy_gate", (char *)".", (char *)"build",
                    (char *)base,        (char *)"2", nullptr};
    ran_count = running = most_running = 0;
    const char *text = tool_test_errors(gate_printing, 5, argv, "errors", status);
    Test_Check(running == 0 && most_running <= 2, "every unit is waited for, two at once");
    return text;
}

static void passes(const char *base, const char *what) {
    int status = 0;
    Test_Check(*gate_run(base, &status) == '\0' && status == EXIT_SUCCESS, what);
}

static void fails(const char *base, const char *says) {
    int status = 0;
    const char *text = gate_run(base, &status);
    Test_Check(status != EXIT_SUCCESS && strstr(text, says) != nullptr, says);
}

static bool ran_exactly(const char *first, const char *second) {
    const int wanted = second == nullptr ? 1 : 2;
    return ran_count == wanted && strcmp(ran[0], first) == 0 &&
           (second == nullptr || strcmp(ran[1], second) == 0);
}

/** A compile database in the layout CMake writes: one key per line. */
static void database(const char *const units[], int count) {
    FILE *file = fopen("build/compile_commands.json", "w");
    Test_Check(file != nullptr, "the database opens");
    (void)fputs("[\n", file);
    for (int i = 0; i < count; i++)
        (void)fprintf(file,
                      "{\n  \"directory\": \"%s/build\",\n  \"command\": \"cc\",\n"
                      "  \"file\": \"%s/%s\",\n  \"output\": \"x.o\"\n}%s\n",
                      root, root, units[i], i + 1 < count ? "," : "");
    Test_Check(fputs("]\n", file) >= 0 && fclose(file) == 0, "the database is written");
}

static void expect_file(const char *path, const char *text) {
    char read[256] = "";
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr, path);
    (void)!fread(read, 1, sizeof read - 1, file);
    Test_Check(fclose(file) == 0 && strcmp(read, text) == 0, path);
}

static const char *const units[] = {"code/a/a.c", "code/a/user.c", "tests/b/b.c"};

static void check_selection(void) {
    int status = 0;
    changed = "";
    passes("base", "no change");
    Test_Check(ran_count == 0, "nothing runs with no change");
    changed = "code/a/a.h\ntests/b/b.c\n";
    passes("base", "clean units");
    Test_Check(ran_exactly("code/a/user.c", "tests/b/b.c"),
               "a header selects its includer and a source itself");
    /* Each unit once, by the whole file name and also behind a folder. */
    tool_test_text("code/a/a.c", "#include \"a/c.h\"\n#include \"a.h\"\n");
    tool_test_text("tests/b/b.c", "#include \"xa.h\"\n#include \"a_h\"\n");
    changed = "code/a/a.h\ncode/a/c.h\n";
    passes("headers", "clean header units");
    Test_Check(ran_exactly("code/a/a.c", "code/a/user.c"), "only the includers run");
    changed = "";
    config_changed = ".clang-tidy\n";
    passes("base", "a clean full scan");
    Test_Check(ran_count == 3, "a change to the config scans every unit");
    config_changed = "";
    Test_Check(*gate_run("FULL", &status) == '\0' && ran_count == 3, "FULL scans every unit");
}

static void check_baseline(void) {
    changed = "tests/b/b.c\n";
    finding_unit = "tests/b/b.c";
    finding_count = 1;
    fails("base", "tidy: tests/b/b.c has 1 finding(s), the baseline allows 0");
    fails("base", "bugprone-fake");
    tool_test_text("tools/ci/tidy-baseline.txt", "tests/b/b.c 1\n");
    passes("base", "a finding of the baseline");
    finding_count = 2;
    fails("base", "has 2 finding(s), the baseline allows 1");
    finding_unit = "code/a/a.c";
    finding_count = 3;
    Test_Check(setenv("TIDY_UPDATE", "1", 1) == 0, "the update is asked for");
    fails("base", "TIDY_UPDATE needs FULL");
    passes("FULL", "the update");
    expect_file("tools/ci/tidy-baseline.txt", "code/a/a.c 3\n");
    Test_Check(unsetenv("TIDY_UPDATE") == 0, "the update ends");
}

/** A path with the retired console text is listed with an at sign. */
static void check_retired_text(void) {
    static const char *const retired[] = {"code/n6"
                                          "4/z.c"};
    tool_test_folder("code/n6"
                     "4");
    tool_test_text(retired[0], "int z;\n");
    database(retired, 1);
    finding_unit = retired[0];
    finding_count = 1;
    tool_test_text("tools/ci/tidy-baseline.txt", "code/@/z.c 1\n");
    passes("FULL", "an at sign baseline row");
    finding_count = 2;
    fails("FULL", "code/@/z.c has 2");
    fails("FULL", "z.c:2:1: warning");
}

static void check_upper_header_and_launcher(void) {
    static const char *const upper[] = {"code/a/a.c", "code/a/upper.c"};
    tool_test_text("code/a/upper.c", "#include \"a/UP.H\"\n");
    database(upper, 2);
    finding_count = 0;
    changed = "code/a/UP.H\n";
    passes("HEAD", "a clean uppercase header run");
    Test_Check(ran_exactly("code/a/upper.c", nullptr), "an uppercase header selects its unit");
    Test_Check(setenv("CLANG_TIDY_LAUNCHER", "a launcher;first", 1) == 0, "a launcher is named");
    finding_unit = "code/a/upper.c";
    finding_count = 1;
    fails("FULL", "code/a/upper.c has 1 finding");
    Test_Check(ran_exactly("code/a/upper.c", nullptr), "the unit the launcher knows does not run");
    Test_Check(strstr(printed, "1 unit(s) ran, 1 came from the store") != nullptr,
               "the units left out are counted");
    Test_Check(unsetenv("CLANG_TIDY_LAUNCHER") == 0, "no launcher");
}

int main(int argc, char **argv) {
    static const char *const folders[] = {"code",  "code/a",   "tests", "tests/b",
                                          "tools", "tools/ci", "build"};
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0 && getcwd(root, sizeof root) != nullptr,
               "the work folder opens");
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        tool_test_folder(folders[i]);
    Test_Check(remove("tools/ci/tidy-baseline.txt") == 0 || errno == ENOENT, "the file is removed");
    tool_test_text("code/a/a.c", "int a;\n");
    tool_test_text("code/a/user.c", "#include \"a.h\"\n");
    tool_test_text("tests/b/b.c", "int b;\n");
    tool_test_text("fake-tidy", "");
    Test_Check(chmod("fake-tidy", 0700) == 0 && setenv("CLANG_TIDY", "./fake-tidy", 1) == 0 &&
                   setenv("TMPDIR", root, 1) == 0,
               "the fake program is named");
    Test_Check(unsetenv("TIDY_UPDATE") == 0 && unsetenv("CLANG_TIDY_LAUNCHER") == 0,
               "no outer settings");
    database(units, 3);
    check_selection();
    check_baseline();
    check_retired_text();
    check_upper_header_and_launcher();
    Test_Check(remove("build/compile_commands.json") == 0, "the database is removed");
    fails("FULL", "compile_commands.json is missing");
    return EXIT_SUCCESS;
}
