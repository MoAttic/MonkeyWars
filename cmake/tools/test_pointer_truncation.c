/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pointer truncation check over a faked clang-tidy. The Host_Run linked here prints the findings,
 * so no program starts. */
#include "tool_test.h"

#define main pointer_truncation_main
#include "pointer_truncation.c"
#undef main

static const char *fixture_says;
static bool units_pass;
static int runs;
static char second[2048];

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(errors == nullptr && strcmp(arguments[0], "tidy") == 0, "clang-tidy is started");
    if (runs++ == 0) {
        Test_Check(fputs(fixture_says, out) >= 0, "the findings are written");
        return false;
    }
    size_t used = 0;
    for (int i = 4; arguments[i] != nullptr; i++) {
        Test_Check(Com_Format(second + used, sizeof second - used, "%s ", arguments[i]), "fits");
        used += strlen(second + used);
    }
    return units_pass;
}

static int check(const char *program, const char **said) {
    char includes[] = "/one|/two";
    char *argv[] = {(char *)"pointer_truncation", (char *)program, (char *)".", includes, nullptr};
    int status = 0;
    runs = 0;
    static char out[4096];
    tool_test_capture(pointer_truncation_main, 4, argv, "said", stderr, out, sizeof out, &status);
    *said = out;
    return status;
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    static const char *const folders[] = {"tests",     "tests/fixtures", "code",
                                          "code/game", "code/game/src",  "code/game/src/a"};
    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++)
        tool_test_folder(folders[i]);
    tool_test_text("tests/fixtures/pointer_truncation.c",
                   "#define N(p) (int)p\nint a; /* TRUNCATES */\nint b;\n");
    tool_test_text("code/game/src/z.c", "uintptr_t z;\n");
    tool_test_text("code/game/src/a/b.c", "intptr_t b;\n");
    tool_test_text("code/game/src/a/c.c", "int c;\n");
    tool_test_text("code/game/src/a/d.h", "intptr_t d;\n");
    static const char good[] = "pointer_truncation.c:2:1: error: a native pointer is narrowed\n"
                               "pointer_truncation.c:1:1: note: from the macro\n";
    const char *said = nullptr;

    fixture_says = good;
    units_pass = true;
    Test_Check(check("tidy", &said) == 0 && runs == 2, "a clean tree passes");
    static const char units_read[] = "./code/game/src/a/b.c ./code/game/src/z.c -- -std=gnu23 ";
    Test_Check(strncmp(second, units_read, sizeof units_read - 1) == 0 &&
                   strstr(second, " -I/one -I/two -I./tests ") != nullptr,
               "the units that name the types are read with the game includes");
    units_pass = false;
    Test_Check(check("tidy", &said) != 0 && strstr(said, "must stay pointers"), "a unit is refused");

    fixture_says = "";
    Test_Check(check("tidy", &said) != 0 && runs == 1 && strstr(said, "line 2 is not reported"),
               "a marked line must be reported");
    fixture_says = "pointer_truncation.c:2:1: error: a native pointer is narrowed\n"
                   "pointer_truncation.c:3:1: error: a native pointer is narrowed\n";
    Test_Check(check("tidy", &said) != 0 && strstr(said, "clean line 3 is reported"),
               "a clean line must not be reported");
    Test_Check(check("RAGE_CLANG_TIDY-NOTFOUND", &said) != 0 && runs == 0 &&
                   strstr(said, "clang-tidy is missing"),
               "a missing clang-tidy stops the check");
    return 0;
}
