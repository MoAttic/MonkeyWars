/* SPDX-License-Identifier: GPL-3.0-or-later */
/* layer_audit over a written tree. The Host_Run linked here answers for git and ctest, so nothing
 * real runs. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#include <fnmatch.h>

#define main layer_audit_main
#include "layer_audit.c"
#undef main

enum { MOST_TRACKED = 16 };

/* What the fake git tracks and the fake ctest lists. */
static const char *files[MOST_TRACKED];
static char listing[1024];
static bool ctest_fails;
static bool no_checkout;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    if (strcmp(arguments[0], "ctest") == 0) {
        Test_Check(strcmp(arguments[3], "-N") == 0, "ctest only lists");
        return fputs(listing, out) >= 0 && fflush(out) == 0 && !ctest_fails;
    }
    Test_Check(strcmp(arguments[0], "git") == 0, "only git and ctest run");
    if (no_checkout)
        return false;
    if (strcmp(arguments[1], "rev-parse") == 0)
        return fputs("true\n", out) >= 0 && fflush(out) == 0;
    Test_Check(strcmp(arguments[1], "ls-files") == 0, "git lists files");
    for (int i = 0; i < MOST_TRACKED && files[i] != nullptr; i++)
        for (int wanted = 4; arguments[wanted] != nullptr; wanted++)
            if (fnmatch(arguments[wanted], files[i], 0) == 0) {
                Test_Check(fwrite(files[i], 1, strlen(files[i]) + 1, out) == (strlen(files[i]) + 1),
                           "the bytes are written");
                break;
            }
    return fflush(out) == 0;
}

static void track(const char *path, const char *content) {
    int at = 0;
    tool_test_text(path, content);
    while (at < MOST_TRACKED && files[at] != nullptr && strcmp(files[at], path) != 0)
        at++;
    Test_Check(at < MOST_TRACKED, "the fake tracks another file");
    files[at] = path;
}

static void forget(void) {
    memset(files, 0, sizeof files);
}

static void list_one(const char *name, const char *labels) {
    Test_Check(Com_Format(listing, sizeof listing,
                          "Test command: x\nWorking Directory: y\nLabels: %s\n  Test #1: %s\n",
                          labels, name),
               "the text fits its buffer");
}

static const char *audit(const char *mode, const char *last, int *status) {
    char *argv[] = {(char *)"layer_audit", (char *)".",  (char *)mode,
                    (char *)"build",       (char *)last, nullptr};
    return tool_test_errors(layer_audit_main, last == nullptr ? 4 : 5, argv, "errors", status);
}

static void ok(const char *what) {
    int status = 0;
    Test_Check(*audit("mocking", nullptr, &status) == '\0' && status == EXIT_SUCCESS, what);
}

static void nok(const char *says) {
    int status = 0;
    const char *text = audit("mocking", nullptr, &status);
    Test_Check(status != EXIT_SUCCESS && strstr(text, says) != nullptr, says);
}

static const char quiet_source[] = "int main(void) { return 0; }\n";
static const char quiet_cmake[] = "add_test(NAME fast_ok COMMAND t)\n";
static const char rom_cmake[] = "add_test(NAME rom_t COMMAND t \"${RAGE_DECOMP_ROM}\")\n";
static const char hardware[] = "void f(void) { SDL_Init(SDL_INIT_VIDEO); }\n";

static void reset(void) {
    forget();
    Test_Check(remove("tools/ci/mock-audit-allow.txt") == 0 || errno == ENOENT,
               "the file is removed");
    track("tests/x/t.c", quiet_source);
    track("tests/x/CMakeLists.txt", quiet_cmake);
    list_one("fast_ok", "unit");
}

static void check_layer_rules(void) {
    reset();
    ok("a mocked unit test");
    list_one("both", "unit slice");
    nok("both is in a fast and a slow layer");
    list_one("nolayer", "crash");
    nok("nolayer has no layer");
}

static void check_roms(void) {
    reset();
    track("tests/x/CMakeLists.txt", rom_cmake);
    list_one("rom_t", "unit");
    nok("rom_t reaches a real ROM");
    list_one("rom_t", "slice");
    ok("a slice ROM test");
    track("tests/a b/CMakeLists.txt", "add_test(NAME other COMMAND t)\n");
    list_one("rom_t", "unit");
    nok("rom_t reaches a real ROM");
    track("tests/x/CMakeLists.txt",
          "add_test(NAME rom-t.usa COMMAND t\n    \"${RAGE_DECOMP_ROM}\")\n");
    list_one("rom-t.usa", "unit");
    nok("rom-t.usa reaches a real ROM");
}

static void check_sources(void) {
    reset();
    track("tests/x/t.c", hardware);
    nok("tests/x/t.c touches real hardware");
    track("tools/ci/mock-audit-allow.txt", "hardware tests/x/t.c\n");
    ok("a listed hardware file");
    track("tests/x/t.c", "void f(void) { fopen(\"/etc/passwd\", \"r\"); }\n");
    nok("touches the real disk");
    reset();
    track("tests/x/my test.c", hardware);
    nok("my test.c touches real hardware");
    track("tools/ci/mock-audit-allow.txt", "hardware tests/x/my test.c\n");
    ok("a listed file with a space");
    reset();
    track("tests/x/t\xc3\xa9.c", hardware);
    nok("t\xc3\xa9.c touches real hardware");
    reset();
    track("code/sys/tests/t.c", hardware);
    nok("code/sys/tests/t.c touches real hardware");
    reset();
    track("tests/x/run.sh", "CC=\"${CC:-gcc}\"\n");
    nok("run.sh defaults the compiler to gcc");
}

static void check_failures(void) {
    reset();
    ctest_fails = true;
    nok("ctest failed");
    ctest_fails = false;
    listing[0] = '\0';
    nok("lists no test");
    reset();
    no_checkout = true;
    nok("is not a git checkout");
    no_checkout = false;
}

static void compiler(const char *id, const char *switches, const char *last, bool passes) {
    int status = 0;
    char line[64];
    Test_Check(Com_Format(line, sizeof line, "set(CMAKE_C_COMPILER_ID \"%s\")\n", id),
               "the text fits its buffer");
    tool_test_text("build/CMakeFiles/3.0/CMakeCCompiler.cmake", line);
    tool_test_text("build/CMakeCache.txt", switches);
    (void)audit("compiler", last, &status);
    Test_Check((status == EXIT_SUCCESS) == passes, switches);
}

static void check_compilers(void) {
    static const char on[] = "RAGE_SANITIZERS:BOOL=ON\nCMAKE_COMPILE_WARNING_AS_ERROR:BOOL=ON\n";
    static const char off[] = "RAGE_SANITIZERS:BOOL=OFF\nCMAKE_COMPILE_WARNING_AS_ERROR:BOOL=ON\n";
    compiler("GNU", on, "sanitizers", false);
    compiler("Clang", on, "sanitizers", true);
    compiler("Clang", off, "sanitizers", false);
    compiler("Clang", off, nullptr, true);
    /* A misspelt last argument must not skip the sanitizer checks. */
    compiler("Clang", on, "sanitizer", false);
}

int main(int argc, char **argv) {
    static const char *const folders[] = {"tests",
                                          "tests/x",
                                          "tests/a b",
                                          "code",
                                          "code/sys",
                                          "code/sys/tests",
                                          "tools",
                                          "tools/ci",
                                          "build",
                                          "build/CMakeFiles",
                                          "build/CMakeFiles/3.0"};
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        tool_test_folder(folders[i]);
    check_layer_rules();
    check_roms();
    check_sources();
    check_failures();
    compiler("GNU", "", nullptr, false);
    check_compilers();
    return EXIT_SUCCESS;
}
