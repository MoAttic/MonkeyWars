/* SPDX-License-Identifier: GPL-3.0-or-later */
/* fatal_lint over written trees: a new G_Fatal needs its invariant, a stop after a retry needs one
 * even when the list names it, and the list holds no row without a call. The Host_Run linked here
 * answers for git. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#define main fatal_lint_main
#include "fatal_lint.c"
#undef main

#define UNIT "code/game/a.c"

static const char *work;
static char errors_path[1024];
static bool git_answers = true;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    static const char tracked[] = UNIT "\0code/game/gone.c\0code/game/tests/t.c\0code/game/a.txt";
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "ls-files") == 0 &&
                   strcmp(arguments[4], "code") == 0 && arguments[5] == nullptr,
               "git lists the sources of the game");
    return git_answers && fwrite(tracked, 1, sizeof tracked, out) == sizeof tracked &&
           fflush(out) == 0;
}

/** What the lint says about a unit and a list, and its exit status. */
static const char *lint(const char *unit, const char *list, int *status) {
    char *argv[] = {(char *)"fatal_lint", (char *)work, nullptr};
    tool_test_text(UNIT, unit);
    tool_test_text(SITES, list);
    return tool_test_errors(fatal_lint_main, 2, argv, errors_path, status);
}

static void passes(const char *unit, const char *list, const char *what) {
    int status = 0;
    const char *said = lint(unit, list, &status);
    Test_Check(status == EXIT_SUCCESS && *said == '\0', what);
}

static void refused(const char *unit, const char *list, const char *says) {
    int status = 0;
    const char *said = lint(unit, list, &status);
    Test_Check(status == EXIT_FAILURE && strstr(said, says) != nullptr, says);
    Test_Check(strstr(said, "fatal-lint: 1 finding(s)") != nullptr, "and nothing else is refused");
}

static void check_new_calls(void) {
    static const char bare[] =
        "void f(void) {\n    if (g()) {\n        G_Fatal(\"no %d\", 1);\n    }\n}\n";
    refused(bare, "", "F1 " UNIT ":3:");
    passes(bare, "# calls from before\n" UNIT " \"no %d\"\n", "a listed call passes");
    refused("void f(void) {\n    G_Fatal(\"a\");\n    G_Fatal(\"a\");\n}\n", UNIT " \"a\"\n",
            "F1 " UNIT ":3:");
    refused("void f(void) {\n    G_Fatal(why);\n}\n", UNIT " \"why\"\n" UNIT " why\n", "F3 ");
    passes("_Noreturn void G_Fatal(const char *format, ...);\n"
           "/* G_Fatal(\"in a comment\") */\nconst char *s = \"G_Fatal(\";\n",
           "", "a prototype, a comment and a literal are no calls");
}

static void check_reasons(void) {
    passes("void f(void) {\n    // invariant: every pack holds it\n    G_Fatal(\"a\");\n}\n", "",
           "a reason above the call justifies it");
    passes("void f(void) {\n    /* The body.\n     * invariant: every pack\n     * holds it */\n"
           "    if (x) G_Fatal(\"a\");\n}\n",
           "", "a comment of more lines may hold the reason");
    passes(
        "void f(void) {\n    G_Fatal(\"a %d\",\n            1); /* invariant: x is never 1 */\n}\n",
        "", "a reason beside the call justifies it");
    refused("void f(void) {\n    // invariant: yes\n    G_Fatal(\"a\");\n}\n", "",
            "F1 " UNIT ":3:");
    refused("void f(void) {\n    // every pack holds it\n    G_Fatal(\"a\");\n}\n", "",
            "F1 " UNIT ":3:");
    refused("void f(void) {\n    // invariant: every pack holds it\n\n    G_Fatal(\"a\");\n}\n", "",
            "F1 " UNIT ":4:");
    refused("void f(void) {\n    G_Fatal(\"a\"); // invariant: every pack holds it\n"
            "    G_Fatal(\"b\");\n}\n",
            "", "F1 " UNIT ":3:");
}

/** The chickens as they first landed: 32 random floor lookups in one function, the stop in the
 * next, and a match start that calls it for every level load. */
static void check_retries(void) {
    static const char chickens[] = "static bool spawn_place(World *world, Place *place) {\n"
                                   "    for (int i = 0; i < 32; i++) {\n"
                                   "        const int node = Graphu64_NextEventRandom() % count;\n"
                                   "        if (find_floor(world, node, place)) {\n"
                                   "            return true;\n"
                                   "        }\n"
                                   "    }\n"
                                   "    return false;\n"
                                   "}\n"
                                   "\n"
                                   "static void hatch(World *world) {\n"
                                   "    Place place;\n"
                                   "    if (!spawn_place(world, &place)) {\n"
                                   "        G_Fatal(\"no floor\");\n"
                                   "    }\n"
                                   "}\n";
    refused(chickens, UNIT " \"no floor\"\n", "F2 " UNIT ":14:");
    refused(chickens, "", "F2 " UNIT ":14:");
    static const char *const loops[] = {
        "    for (int attempt = 0; attempt < 9; attempt++)\n        if (g()) return;\n",
        "    while (n < SPAWN_TRIES && !g())\n        n++;\n",
        "    do {\n        n = rand();\n    } while (n > 9);\n",
    };
    for (size_t i = 0; i < sizeof loops / sizeof *loops; i++) {
        char unit[512];
        Test_Check(
            Com_Format(unit, sizeof unit, "void f(void) {\n%s    G_Fatal(\"a\");\n}\n", loops[i]),
            "the text fits its buffer");
        refused(unit, UNIT " \"a\"\n", "F2 " UNIT ":");
        Test_Check(Com_Format(unit, sizeof unit,
                              "void f(void) {\n%s    // invariant: a graph always has floor\n"
                              "    G_Fatal(\"a\");\n}\n",
                              loops[i]),
                   "the text fits its buffer");
        passes(unit, "", "a reason holds after a retry too");
    }
    passes(
        "void f(void) {\n    for (i = 0; i < entries; i++)\n        g(i);\n    G_Fatal(\"a\");\n}\n"
        "void h(void) {\n    for (i = 0; i < 9; i++)\n        g(rand());\n}\n",
        UNIT " \"a\"\n", "a plain loop is no retry, and neither is one of another function");
}

static void check_list(void) {
    refused("int x;\n", UNIT " \"a\"\n", "F3 " SITES);
    refused("void f(void) {\n    G_Fatal(\"a\"); /* invariant: this never runs */\n}\n",
            UNIT " \"a\"\n", "F3 " SITES);
    char *argv[] = {(char *)"fatal_lint", (char *)work, (char *)"--list", nullptr};
    char out_path[1024];
    char rows_printed[256];
    int status = 0;
    Test_Check(Com_Format(out_path, sizeof out_path, "%s/out", work), "the text fits its buffer");
    tool_test_text(UNIT,
                   "void f(void) {\n    G_Fatal(\"it's %d\", 1'000);\n    G_Fatal(why);\n}\n");
    tool_test_capture(fatal_lint_main, 3, argv, out_path, stdout, rows_printed, sizeof rows_printed,
                      &status);
    Test_Check(status == EXIT_SUCCESS &&
                   strcmp(rows_printed, UNIT " \"it's %d\"\n" UNIT " why\n") == 0,
               "the list prints one row for each call");
}

static void check_broken_runs(void) {
    int status = 0;
    git_answers = false;
    (void)lint("int x;\n", "", &status);
    Test_Check(status == EXIT_FAILURE, "a tree git cannot list fails");
    git_answers = true;
    Test_Check(remove(SITES) == 0, "the list is removed");
    char *argv[] = {(char *)"fatal_lint", (char *)work, (char *)"--write", nullptr};
    Test_Check(strstr(tool_test_errors(fatal_lint_main, 2, argv, errors_path, &status),
                      "cannot be read") != nullptr &&
                   status == USAGE,
               "a missing list fails");
    Test_Check(strstr(tool_test_errors(fatal_lint_main, 3, argv, errors_path, &status), "usage") !=
                       nullptr &&
                   status == USAGE,
               "an unknown option fails");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    work = argv[1];
    tool_test_folder(work);
    Test_Check(Com_Format(errors_path, sizeof errors_path, "%s/errors", work),
               "the text fits its buffer");
    Test_Check(chdir(work) == 0, "the work folder opens");
    static const char *const folders[] = {"tools", "tools/ci", "code", "code/game",
                                          "code/game/tests"};
    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++)
        tool_test_folder(folders[i]);
    tool_test_text("code/game/tests/t.c", "void f(void) {\n    G_Fatal(\"a test may\");\n}\n");
    check_new_calls();
    check_reasons();
    check_retries();
    check_list();
    check_broken_runs();
    return EXIT_SUCCESS;
}
