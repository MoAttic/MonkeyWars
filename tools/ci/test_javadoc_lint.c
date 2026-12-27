/* SPDX-License-Identifier: GPL-3.0-or-later */
/* javadoc_lint over a written tree. The Host_Run linked here answers for git. Takes a work
 * folder. */
#include "tool_test.h"

#define main javadoc_lint_main
#include "javadoc_lint.c"
#undef main

/* The paths the one commit adds, each ended by a newline. */
static const char *added_paths = "";

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "diff-tree") == 0,
               "a named commit needs only diff-tree");
    Test_Check(strcmp(arguments[3], "-M") == 0 && strcmp(arguments[7], "--diff-filter=A") == 0 &&
                   arguments[9] == nullptr,
               "git lists only added files and sees a moved one as moved");
    if (strcmp(arguments[8], "unknown") == 0)
        return false;
    for (const char *at = added_paths; *at != '\0'; at++)
        (void)fputc(*at == '\n' ? '\0' : *at, out);
    return fflush(out) == 0;
}

static const char *errors_of(int *status) {
    char *argv[] = {(char *)"javadoc_lint", (char *)".", nullptr};
    return tool_test_errors(javadoc_lint_main, 2, argv, "errors", status);
}

static void expect_ok(const char *paths, const char *what) {
    int status = 0;
    added_paths = paths;
    Test_Check(*errors_of(&status) == '\0' && status == EXIT_SUCCESS, what);
}

static void expect_refused(const char *source, const char *says, const char *what) {
    int status = 0;
    tool_test_text("code/new/bad.c", source);
    added_paths = "code/new/bad.c\n";
    Test_Check(strstr(errors_of(&status), says) != nullptr && status == EXIT_FAILURE, what);
}

static const char documented[] =
    "/**\n * Add two numbers.\n * @param a first number\n * @param b second number\n"
    " * @return the sum\n */\nint Add(int a, int b) {\n    return a + b;\n}\n\n"
    "/**\n * Reset the counter.\n */\nstatic void Reset(void) {\n}\n\n"
    "/**\n * Call a callback over a table.\n * @param table the values\n"
    " * @param visit called once per value\n * @return the count visited\n */\n"
    "int Visit(const int table[4], void (*visit)(int, int)) {\n"
    "    return table[0] + (visit != 0);\n}\n\n"
    "/**\n * Wrapped signature.\n * @param first the first\n * @param second the second\n"
    " * @return zero\n */\nint Wrapped(int first,\n            int second)\n{\n"
    "    return first + second;\n}\n\nint Declared(int a);\n";

static void check_rules(void) {
    tool_test_text("code/new/good.c", documented);
    expect_ok("code/new/good.c\n", "documented functions");
    expect_refused("int Bare(int a) {\n    return a;\n}\n",
                   "code/new/bad.c:1: Bare has no /** comment", "a function with no comment");
    expect_refused("/* Not a javadoc block. */\nint Plain(void) {\n    return 1;\n}\n",
                   "Plain has no /** comment", "a plain comment");
    expect_refused("/**\n * Summary.\n * @param a first\n * @return sum\n */\n"
                   "int TwoArgs(int a, int b) {\n    return a + b;\n}\n",
                   "TwoArgs is missing @param b", "a missing @param");
    expect_refused("/**\n * Summary.\n * @param a first\n */\n"
                   "int NoReturn(int a) {\n    return a;\n}\n",
                   "NoReturn is missing @return", "a missing @return");
    expect_refused("/**\n * @param a first\n * @return the value\n */\n"
                   "int NoSummary(int a) {\n    return a;\n}\n",
                   "NoSummary has no summary line", "a missing summary");
    expect_refused("/**\n * Summary.\n */\nvoid *Pointer(void) {\n    return 0;\n}\n",
                   "Pointer is missing @return", "a void pointer is a return value");
}

static void check_scope(void) {
    tool_test_text("code/old/old.c", "int old(int a) {\n    return a + 1;\n}\n");
    tool_test_text("tools/outside.c", "int outside(void) {\n    return 1;\n}\n");
    expect_ok("", "a commit that only moves or edits files");
    expect_ok("tools/outside.c\ncode/new/gone.c\n", "a file outside code, and one gone again");
    int status = 0;
    Test_Check(setenv("CI_COMMITS", "unknown", 1) == 0, "the commit is named");
    Test_Check(strstr(errors_of(&status), "cannot read the commit unknown") != nullptr &&
                   status == EXIT_FAILURE,
               "a commit git cannot read stops the lint");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    tool_test_folder("code");
    tool_test_folder("code/new");
    tool_test_folder("code/old");
    tool_test_folder("tools");
    Test_Check(setenv("CI_COMMITS", "one", 1) == 0, "the commit is named");
    check_rules();
    check_scope();
    return EXIT_SUCCESS;
}
