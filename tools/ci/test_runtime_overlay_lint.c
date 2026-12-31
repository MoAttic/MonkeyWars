/* SPDX-License-Identifier: GPL-3.0-or-later */
/* runtime_overlay_lint over the fixtures of tests/runtime_overlay_lint and over written trees: the
 * clean fixture passes, each bad fixture fails on its own rule only. The Host_Run linked here
 * answers for git. Takes a work folder and the checkout. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#define main runtime_overlay_lint_main
#include "runtime_overlay_lint.c"
#undef main

#define FIXTURES "tests/runtime_overlay_lint"

/* The tracked files of the written repository, each ended by a newline. */
static const char *tracked_paths = "";
static char errors_path[PATH_ROOM];

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "ls-files") == 0 &&
                   strcmp(arguments[4], "code/game") == 0 && arguments[5] == nullptr,
               "git lists the sources of the game");
    for (const char *at = tracked_paths; *at != '\0'; at++)
        (void)fputc(*at == '\n' ? '\0' : *at, out);
    return fflush(out) == 0;
}

static const char *lint(const char *root, const char *scan, const char *wire, int *status) {
    char *argv[] = {(char *)"runtime_overlay_lint", (char *)root, (char *)scan, (char *)wire,
                    nullptr};
    return tool_test_errors(runtime_overlay_lint_main, scan == nullptr ? 2 : 4, argv, errors_path,
                            status);
}

static void refused(const char *root, const char *scan, const char *wire, const char *says) {
    int status = 0;
    const char *text = lint(root, scan, wire, &status);
    Test_Check(status != EXIT_SUCCESS && strstr(text, says) != nullptr, says);
}

/** Each bad fixture is refused by its own rule and by no other. */
static void check_fixtures(const char *checkout) {
    int status = 0;
    Test_Check(*lint(checkout, FIXTURES "/clean", FIXTURES "/wire_records.txt", &status) == '\0' &&
                   status == EXIT_SUCCESS,
               "the clean fixture passes");
    for (int rule = 1; rule <= 8; rule++) {
        char folder[PATH_ROOM];
        char own[PATH_ROOM];
        Test_Check(Com_Format(folder, sizeof folder, FIXTURES "/l%d", rule),
                   "the text fits its buffer");
        Test_Check(Com_Format(own, sizeof own, "runtime-overlay-lint: L%d %s/", rule, folder),
                   "the text fits its buffer");
        const char *text = lint(checkout, folder, FIXTURES "/wire_records.txt", &status);
        Test_Check(status == EXIT_FAILURE && strstr(text, own) != nullptr, own);
        for (const char *at = strstr(text, "runtime-overlay-lint: L"); at != nullptr;
             at = strstr(at + 1, "runtime-overlay-lint: L"))
            Test_Check(at[strlen("runtime-overlay-lint: L")] == '0' + rule, own);
    }
    refused(checkout, FIXTURES "/clean", FIXTURES "/missing.txt", "does not exist");
}

static void check_written_tree(const char *work) {
    static const char pad[] = "struct Loose {\n    unsigned char pad[4];\n};\n";
    tool_test_folder("a dir");
    tool_test_text("wire.txt", "# none\n");
    tool_test_text("a dir/my view.c", pad);
    refused(work, "a dir", "wire.txt", "L1 a dir/my view.c:2:");
    static const char *const names[] = {"p0", "p1C", "gap12", "unused0", "unobserved0"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        char text[PATH_ROOM];
        int status = 0;
        Test_Check(Com_Format(text, sizeof text, "typedef struct {\n    char %s[4];\n} Loose;\n", names[i]),
                   "the text fits its buffer");
        tool_test_text("a dir/my view.c", text);
        refused(work, "a dir", "wire.txt", "L1 a dir/my view.c:2:");
        /* The same name is no finding as a local array of a function. */
        Test_Check(Com_Format(text, sizeof text, "void f(void) {\n    char %s[4] = {0};\n    %s[1] = 0;\n}\n",
                              names[i], names[i]),
                   "the text fits its buffer");
        tool_test_text("a dir/my view.c", text);
        Test_Check(*lint(work, "a dir", "wire.txt", &status) == '\0' && status == EXIT_SUCCESS, names[i]);
    }
    tool_test_text("a dir/my view.c", "int x = STORAGE_VIEW;\n");
    refused(work, "a dir", "wire.txt", "L3 a dir/my view.c:1:");
    static const char *const strides[] = {
        "int p = (int)(a % 744U);\n",  "at += 744;\n",         "p = base + i * 0x2E8;\n",
        "n = (p - base) / 0x2e8u;\n", "p = 744UL * i + base;\n", "/* ends */ at -= 744;\n"};
    for (size_t i = 0; i < sizeof strides / sizeof strides[0]; i++) {
        tool_test_text("a dir/my view.c", strides[i]);
        refused(work, "a dir", "wire.txt", "L8 a dir/my view.c:1:");
    }
    tool_test_text("bad.txt", "Lonely\n");
    refused(work, "a dir", "bad.txt", "malformed line 'Lonely'");
}

static void check_tracked_scan(const char *work) {
    tool_test_folder("tools");
    tool_test_folder("tools/ci");
    tool_test_folder("code");
    tool_test_folder("code/game");
    tool_test_text("tools/ci/wire_records.txt", "# none\n");
    tool_test_text("code/game/vu\xc3\xa9.c", "struct Loose {\n    unsigned char pad[4];\n};\n");
    Test_Check(remove("code/game/a.c") == 0 || errno == ENOENT, "the file is removed");
    /* A tracked file that is gone from the work tree does not stop the scan of the next one. */
    tracked_paths = "code/game/a.c\ncode/game/vu\xc3\xa9.c\n";
    refused(work, nullptr, nullptr, "L1 code/game/vu\xc3\xa9.c");
    tool_test_text("tools/ci/wire_records.txt", "Lost code/gmae/lost.h\n");
    refused(work, nullptr, nullptr, "wire record Lost: file is not under code/game");
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "a work folder and the checkout are given");
    tool_test_folder(argv[1]);
    Test_Check(Com_Format(errors_path, sizeof errors_path, "%s/errors", argv[1]),
               "the text fits its buffer");
    check_fixtures(argv[2]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    check_written_tree(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    check_tracked_scan(argv[1]);
    return EXIT_SUCCESS;
}
