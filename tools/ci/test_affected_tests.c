/* SPDX-License-Identifier: GPL-3.0-or-later */
/* affected_tests over a written source and build tree, with no compiler, ninja or ctest. Takes a
 * work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#define main affected_tests_main
#include "affected_tests.c" // NOLINT(bugprone-suspicious-include)
#undef main

enum { TEXT = 4096 };

static char top[1024];
static char build_folder[1100];

/* lib holds game.c, which reads game.h, which reads deep.h through an include folder. gen.h is
 * written by a custom command from gen.txt. spawned is a program that the link of runner waits for.
 */
static const char ninja[] =
    "# comment\n"
    "include CMakeFiles/rules.ninja\n"
    "build gen.h: CUSTOM_COMMAND @/gen.txt\n"
    "  COMMAND = write\n"
    "build lib.o: C_COMPILER__lib @/code/game.c || order_only\n"
    "  FLAGS = -O2 -include @/code/forced.h\n"
    "  INCLUDES = -I@/build/.src/include $\n"
    "      -isystem @/build -I @/build/_deps\n"
    "build lib.a: C_STATIC_LIBRARY_LINKER__lib lib.o\n"
    "build sub/other.o: C_COMPILER__other @/code/sub/other.c\n"
    "build sub/other: C_EXECUTABLE_LINKER__other sub/other.o\n"
    "build spawned.o: C_COMPILER__spawned @/code/spawned.c\n"
    "build spawned: C_EXECUTABLE_LINKER__spawned spawned.o\n"
    "build runner.o: C_COMPILER__runner @/code/runner.c\n"
    "build runner: C_EXECUTABLE_LINKER__runner runner.o | lib.a || spawned\n";

/* The first test is built. The second is not, so ctest names its program apart. */
static const char listing[] = "1: Test command: @/build/runner\n"
                              "  Test #1: runs\n"
                              "\n"
                              "Could not find executable @/build/sub/other\n"
                              "2: Test command:  \"--data=@/data/table.json\"\n"
                              "  Test   #2: other\n"
                              "3: Test command: /usr/bin/check \"@/docs\" \"@\"\n"
                              "  Test #3: scanner\n"
                              "4: Test command: /usr/bin/guard\n"
                              "  Test #4: motech_guard\n";

/** Writes text with every @ read as the top of the written tree. */
static void write_tree(const char *path, const char *text) {
    char out[TEXT];
    size_t used = 0;
    for (; *text != '\0'; text++) {
        const bool at = *text == '@';
        const int added =
            snprintf(out + used, sizeof out - used, "%.*s%s", at ? 0 : 1, text, at ? top : "");
        Test_Check(added >= 0 && (size_t)added < sizeof out - used, "the text fits");
        used += (size_t)added;
    }
    tool_test_write(path, out, used);
}

static const char *written(const char *path) {
    static char text[TEXT];
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr, path);
    text[fread(text, 1, sizeof text - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, path);
    return text;
}

/** The selection for a change, with what the tool wrote to stderr in errors. */
static const char *selected(const char *changed, const char **errors) {
    write_tree("changed", changed);
    char *argv[] = {
        (char *)"affected_tests", (char *)"select",    top,    build_folder, (char *)"changed",
        (char *)"listing",        (char *)"selection", nullptr};
    int status = 0;
    const char *said = tool_test_errors(affected_tests_main, 7, argv, "errors", &status);
    Test_Check(status == EXIT_SUCCESS, said);
    if (errors != nullptr)
        *errors = said;
    return written("selection");
}

static void reaches(const char *changed, const char *selection) {
    Test_Check(strcmp(selected(changed, nullptr), selection) == 0, changed);
}

static void write_sources(void) {
    static const char *const folders[] = {"code", "code/sub", "include",    "data",
                                          "docs", "build",    "build/_deps"};
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        tool_test_folder(folders[i]);
    tool_test_text("code/game.c", "  #  include \"game.h\"\n#include <stdio.h>\n");
    tool_test_text("code/game.h", "#include <deep.h>\n#include \"gen.h\"\n#include \"game.h\"\n");
    tool_test_text("include/deep.h", "int deep;\n");
    tool_test_text("code/forced.h", "int forced;\n");
    tool_test_text("code/sub/other.c", "#include \"missing.h\"\n#include \"removed.h\"\n");
    tool_test_text("code/spawned.c", "int main(void) { return 0; }\n");
    tool_test_text("code/runner.c", "int main(void) { return 0; }\n");
}

static void check_selection(void) {
    reaches("code/game.c\n", "1,1,");
    reaches("code/game.h\n", "1,1,");
    reaches("include/deep.h\n", "1,1,");
    reaches("code/forced.h\n", "1,1,");
    reaches("gen.txt\n", "1,1,");
    reaches("code/spawned.c\n", "1,1,");
    reaches("code/sub/other.c\n", "2,2,");
    /* A deleted header that a source still includes. */
    reaches("code/sub/removed.h\n", "2,2,");
    reaches("data/table.json\n", "2,2,");
    reaches("docs/page.md\n", "3,3,");
    reaches("include/deep.h\ncode/sub/other.c\n", "1,1,,2");
}

static void check_build_files(void) {
    reaches("code/sub/CMakeLists.txt\n", "");
    reaches("sub/CMakeLists.txt\n", "2,2,");
    reaches("CMakeLists.txt\n", "1,1,,2,3");
    reaches("cmake/a/rules.cmake\n", "1,1,,2,3");
    reaches("CMakePresets.json\n", "1,1,,2,3");
}

static void check_reports(void) {
    const char *errors = nullptr;
    Test_Check(*selected("notes.txt\n", &errors) == '\0', "a file nothing reads selects nothing");
    Test_Check(strstr(errors, "no test reaches notes.txt") != nullptr, errors);
    Test_Check(*selected("", &errors) == '\0' && *errors == '\0', "no change selects nothing");
}

static void check_targets(void) {
    char *argv[] = {(char *)"affected_tests", (char *)"targets", build_folder,
                    (char *)"listing",        (char *)"targets", nullptr};
    Test_Check(affected_tests_main(5, argv) == EXIT_SUCCESS, "targets are written");
    Test_Check(strcmp(written("targets"), "runner\nsub/other\n") == 0, written("targets"));
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_affected_tests WORK");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0 && getcwd(top, sizeof top) != nullptr, argv[1]);
    Test_Check(Com_Format(build_folder, sizeof build_folder, "%s/build", top),
               "the path fits its buffer");
    write_sources();
    write_tree("build/build.ninja", ninja);
    write_tree("listing", listing);
    check_selection();
    check_build_files();
    check_reports();
    check_targets();
    int status = 0;
    char *usage[] = {(char *)"affected_tests", nullptr};
    Test_Check(strstr(tool_test_errors(affected_tests_main, 1, usage, "errors", &status),
                      "usage:") != nullptr &&
                   status == USAGE,
               "a bad call shows the usage");
    return EXIT_SUCCESS;
}
