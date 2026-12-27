/* SPDX-License-Identifier: GPL-3.0-or-later */
/* native_module_lint over a written tree. The Host_Run linked here answers for git. Takes a work
 * folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#include <unistd.h>

#define main native_module_lint_main
#include "native_module_lint.c"
#undef main

enum { TEXT_ROOM = 4096 };

/* What the fake git holds: the one added path, and which of its answers fail. */
static const char *added_path;
static const char *trunk_ref = "";
static bool has_parent;
static const char *listed_range;

static bool answer(FILE *out, const char *text, size_t length) {
    return fwrite(text, 1, length, out) == length && fflush(out) == 0;
}

static bool answer_line(FILE *out, const char *text) {
    return answer(out, text, strlen(text));
}

static bool added_files(char *const arguments[], FILE *out) {
    Test_Check(strcmp(arguments[2], "-r") == 0 && strcmp(arguments[3], "-M") == 0 &&
                   strcmp(arguments[4], "-z") == 0 &&
                   strcmp(arguments[7], "--diff-filter=A") == 0 && arguments[9] == nullptr,
               "git lists only the added files, with no path filter that would hide a rename");
    if (strcmp(arguments[8], "unknown") == 0)
        return false;
    return answer(out, added_path, strlen(added_path) + 1);
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0, "git runs");
    if (strcmp(arguments[1], "diff-tree") == 0)
        return added_files(arguments, out);
    if (strcmp(arguments[1], "for-each-ref") == 0)
        return answer_line(out, trunk_ref);
    if (strcmp(arguments[1], "merge-base") == 0)
        return strcmp(arguments[3], "refs/heads/main") == 0 && answer_line(out, "base\n");
    if (strcmp(arguments[1], "rev-parse") == 0)
        return has_parent && answer_line(out, "parent\n");
    Test_Check(strcmp(arguments[1], "rev-list") == 0, "git lists the commits");
    listed_range = strcmp(arguments[3], "base..HEAD") == 0     ? "base"
                   : strcmp(arguments[3], "parent..HEAD") == 0 ? "parent"
                                                               : nullptr;
    return answer_line(out, "one\ntwo\n");
}

/** Runs the lint on the work folder with its error output in the file "errors", and returns that
 * text. */
static const char *errors_of(int *status) {
    static char text[TEXT_ROOM];
    char *argv[] = {(char *)"native_module_lint", (char *)".", nullptr};
    const int kept = dup(STDERR_FILENO);
    FILE *errors = fopen("errors", "w+");
    Test_Check(kept >= 0 && errors != nullptr && dup2(fileno(errors), STDERR_FILENO) >= 0,
               "the error file opens");
    *status = native_module_lint_main(2, argv);
    Test_Check(fflush(stderr) == 0 && dup2(kept, STDERR_FILENO) >= 0 && close(kept) == 0,
               "the errors return");
    Test_Check(fseek(errors, 0, SEEK_SET) == 0, "the errors read");
    text[fread(text, 1, sizeof text - 1, errors)] = '\0';
    Test_Check(fclose(errors) == 0, "the error file closes");
    return text;
}

static void expect_ok(const char *path, const char *content, const char *what) {
    int status = 0;
    if (content != nullptr)
        tool_test_text(path, content);
    added_path = path;
    Test_Check(*errors_of(&status) == '\0' && status == EXIT_SUCCESS, what);
}

static void expect_refused(const char *path, const char *content, const char *what) {
    int status = 0;
    char named[256];
    tool_test_text(path, content);
    added_path = path;
    Test_Check(Com_Format(named, sizeof named, "native-module-lint: %s:1:", path),
               "the text fits its buffer");
    Test_Check(strstr(errors_of(&status), named) != nullptr && status == EXIT_FAILURE, what);
}

static void check_added_files(void) {
    Test_Check(setenv("CI_COMMITS", "one", 1) == 0, "the commit is named");
    expect_ok("code/new/clean.c", "int clean(void) { return 1; }\n", "a clean new module");
    expect_refused("code/new/split.c", "#if defined(VERSION_US_REV1)\nint a;\n#endif\n",
                   "a VERSION_ split");
    expect_refused("code/new/be.h", "#ifdef __BIG_ENDIAN__\nint b;\n#endif\n",
                   "a big-endian macro");
    expect_refused("code/new/mips.c", "#if _MIPSEB\nint c;\n#endif\n", "a MIPS big-endian macro");
    expect_refused("code/new/CMakeLists.txt",
                   "target_compile_definitions(x PRIVATE VERSION_US_REV1)\n",
                   "a VERSION_ compile definition");
    expect_ok("tools/other/outside.c", "#if defined(VERSION_X)\n#endif\n", "a file outside code");
    expect_ok("code/new/comment.c", "int version_text = 1;\n// VERSION_NOTE in a comment\n",
              "a non preprocessor mention");
    expect_ok("code/new/gone.c", nullptr, "an added file that is gone again");
}

static void check_commits(void) {
    int status = 0;
    added_path = "code/new/clean.c";
    Test_Check(setenv("CI_COMMITS", "unknown", 1) == 0, "the commit is named");
    Test_Check(strstr(errors_of(&status), "cannot read the commit unknown") != nullptr &&
                   status == EXIT_FAILURE,
               "a commit git cannot read stops the lint");
    Test_Check(unsetenv("CI_COMMITS") == 0, "no commit is named");
    trunk_ref = "refs/heads/main\n";
    Test_Check(*errors_of(&status) == '\0' && status == EXIT_SUCCESS &&
                   strcmp(listed_range, "base") == 0,
               "the commits since the merge base are checked");
    trunk_ref = "";
    has_parent = true;
    Test_Check(*errors_of(&status) == '\0' && status == EXIT_SUCCESS &&
                   strcmp(listed_range, "parent") == 0,
               "without a trunk the last commit is checked");
    has_parent = false;
    Test_Check(strstr(errors_of(&status), "no CI_COMMITS and no trunk ref") != nullptr &&
                   status == EXIT_FAILURE,
               "with no base the lint stops");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    tool_test_folder("code");
    tool_test_folder("code/new");
    tool_test_folder("tools");
    tool_test_folder("tools/other");
    Test_Check(remove("code/new/gone.c") == 0 || errno == ENOENT, "the file is removed");
    check_added_files();
    check_commits();
    return EXIT_SUCCESS;
}
