/* SPDX-License-Identifier: GPL-3.0-or-later */
/* format_check over written trees. The Host_Run linked here answers for git from a list of tracked
 * files: it matches the pathspecs and runs the patterns git grep is given, so no program runs.
 * Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#include <fnmatch.h>
#include <regex.h>

#define main format_check_main
#include "format_check.c"
#undef main

enum { MOST_FILES = 32 };

static char tracked[MOST_FILES][128];
static int tracked_count;

static void answer(FILE *out, const char *name, size_t length) {
    Test_Check(fwrite(name, 1, length, out) == (length), "the bytes are written");
    (void)fputc('\0', out);
}

/** One pathspec: a glob on the file name behind any folder, or a folder. */
static bool in_spec(const char *path, const char *spec) {
    if (strncmp(spec, ":(glob)**/", strlen(":(glob)**/")) == 0) {
        const char *slash = strrchr(path, '/');
        return fnmatch(spec + strlen(":(glob)**/"), slash != nullptr ? slash + 1 : path, 0) == 0;
    }
    return strncmp(path, spec, strlen(spec)) == 0 && path[strlen(spec)] == '/';
}

static bool has_match(const char *path, const regex_t *pattern) {
    char line[512];
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr, path);
    bool found = false;
    while (!found && fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        found = regexec(pattern, line, 0, nullptr, 0) == 0;
    }
    Test_Check(fclose(file) == 0, path);
    return found;
}

static bool grep(char *const arguments[], FILE *out) {
    int at = 2;
    int flags = REG_EXTENDED | REG_NOSUB;
    for (; strcmp(arguments[at], "-E") != 0; at++)
        if (strcmp(arguments[at], "-i") == 0)
            flags |= REG_ICASE;
    regex_t pattern;
    Test_Check(regcomp(&pattern, arguments[at + 1], flags) == 0, arguments[at + 1]);
    char *const *specs = arguments[at + 2] == nullptr ? nullptr : arguments + at + 3;
    bool found = false;
    for (int i = 0; i < tracked_count; i++) {
        bool searched = specs == nullptr;
        for (int s = 0; !searched && specs[s] != nullptr; s++)
            searched = in_spec(tracked[i], specs[s]);
        if (searched && has_match(tracked[i], &pattern)) {
            answer(out, tracked[i], strlen(tracked[i]));
            found = true;
        }
    }
    regfree(&pattern);
    return fflush(out) == 0 && found;
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0, "git runs");
    if (strcmp(arguments[1], "rev-parse") == 0)
        return tracked_count > 0 && fputs("head\n", out) >= 0 && fflush(out) == 0;
    if (strcmp(arguments[1], "grep") == 0)
        return grep(arguments, out);
    const bool tree = strcmp(arguments[1], "ls-tree") == 0;
    Test_Check(tree || strcmp(arguments[1], "ls-files") == 0, "git lists the checkout");
    for (int i = 0; i < tracked_count; i++) {
        bool listed = tree || arguments[3] == nullptr;
        for (int s = 3; !listed && arguments[s] != nullptr; s++)
            listed = fnmatch(arguments[s], tracked[i], 0) == 0;
        if (listed)
            answer(out, tracked[i], tree ? strcspn(tracked[i], "/") : strlen(tracked[i]));
    }
    return fflush(out) == 0;
}

/** Writes a file of the tree at root and tracks it. */
static void add(const char *root, const char *path, const char *content) {
    char full[512];
    Test_Check(Com_Format(full, sizeof full, "%s/%s", root, path), "the text fits its buffer");
    for (char *slash = strchr(full, '/'); slash != nullptr; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        tool_test_folder(full);
        *slash = '/';
    }
    tool_test_text(full, content);
    int at = 0;
    while (at < tracked_count && strcmp(tracked[at], path) != 0)
        at++;
    Test_Check(at < MOST_FILES, "the list has room");
    Test_Check(Com_Format(tracked[at], sizeof tracked[0], "%s", path), "the text fits its buffer");
    tracked_count += at == tracked_count;
}

static void untrack(const char *path) {
    for (int i = 0; i < tracked_count; i++)
        if (strcmp(tracked[i], path) == 0) {
            (void)memmove(tracked[i], tracked[--tracked_count], sizeof tracked[0]);
            return;
        }
}

/** A tree that passes the check. */
static void make_tree(const char *root) {
    static const char *const files[] = {
        "code/sys/keep",    "code/qcommon/keep",    "code/renderer/keep", "code/client/keep",
        "code/ui/keep",     "code/game/g_public.h", "packaging/keep",     "tests/install/keep",
        "cmake/game.cmake", "tools/ci/check.sh"};
    tracked_count = 0;
    tool_test_folder(root);
    add(root, "port.json", "{\"format\": 1}\n");
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++)
        add(root, files[i], "x\n");
}

static char home[4096];
static int status_of;

static const char *check(const char *root) {
    char *argv[] = {(char *)"format_check", (char *)root, (char *)"--strict", nullptr};
    static char errors[4096];
    static char printed[256];
    const int kept = dup(STDOUT_FILENO);
    FILE *out = fopen("out", "w+");
    Test_Check(kept >= 0 && out != nullptr && fflush(stdout) == 0 &&
                   dup2(fileno(out), STDOUT_FILENO) >= 0,
               "the output is kept");
    tool_test_capture(format_check_main, 3, argv, "errors", stderr, errors, sizeof errors,
                      &status_of);
    Test_Check(fflush(stdout) == 0 && dup2(kept, STDOUT_FILENO) >= 0 && close(kept) == 0,
               "the output returns");
    Test_Check(fseek(out, 0, SEEK_SET) == 0, "the output reads");
    printed[fread(printed, 1, sizeof printed - 1, out)] = '\0';
    Test_Check(fclose(out) == 0 && chdir(home) == 0, "the work folder returns");
    Test_Check((strstr(printed, "format: ok") != nullptr) == (status_of == EXIT_SUCCESS),
               "ok is printed for a clean tree only");
    return errors;
}

static void passes(const char *root) {
    Test_Check(*check(root) == '\0' && status_of == EXIT_SUCCESS, root);
}

static void refused(const char *root, const char *says) {
    const char *errors = check(root);
    Test_Check(status_of == EXIT_FAILURE && strstr(errors, says) != nullptr, says);
}

static void check_entries(void) {
    make_tree("r1");
    add("r1", "examples/mods/keep", "x\n");
    add("r1", "recomplauncher.json", "{\"format\": 1}\n");
    passes("r1");
    add("r1", "rogue_dir/file.txt", "x\n");
    refused("r1", "unexpected top-level entry rogue_dir");

    make_tree("r2");
    add("r2", ".github/workflows/ci.yml", "name: ci\n");
    add("r2", ".github/workflows/release.yml", "name: rel\n");
    add("r2", ".github/workflows/wiki.yml", "name: wiki\n");
    add("r2", "wiki/Home.md", "x\n");
    passes("r2");
    add("r2", ".github/workflows/extra.yml", "name: extra\n");
    refused("r2", "extra workflow .github/workflows/extra.yml");
    Test_Check(remove("r2/.github/workflows/extra.yml") == 0, "the workflow goes");
    untrack(".github/workflows/extra.yml");
    add("r2", "port.json", "{\"format\": 2}\n");
    refused("r2", "port.json: no \"format\": 1");
    add("r2", "port.json", "{\"format\":1}\n");
    add("r2", "tools/game.z64", "x\n");
    refused("r2", "ROM image tracked");
    untrack("tools/game.z64");
    Test_Check(remove("r2/tests/install/keep") == 0 && remove("r2/tests/install") == 0,
               "a required folder goes");
    untrack("tests/install/keep");
    refused("r2", "missing tests/install");
    add("r2", "tools/ci/format-pending", "tests/install moves later\n");
    refused("r2", "tools/ci/format-pending is not empty");
}

static void check_languages(void) {
    make_tree("r3");
    add("r3", "tools/stray.py", "print(1)\n");
    refused("r3", "Python file tracked: tools/stray.py");
    untrack("tools/stray.py");
    add("r3", "tools/stray", "#!/usr/bin/env python3\nprint(1)\n");
    refused("r3", "Python shebang tracked: tools/stray");

    make_tree("r4");
    add("r4", "tools/helper.sh", "#!/bin/sh\nexit 0\n");
    passes("r4");
    add("r4", "tools/Stray.java", "class Stray {}\n");
    refused("r4", "foreign language file tracked: tools/Stray.java");
    untrack("tools/Stray.java");
    add("r4", "tools/stray", "#!/usr/bin/env perl\nprint 1;\n");
    refused("r4", "foreign language shebang tracked: tools/stray");
}

static void check_python_mentions(void) {
    static const char *const patterns[] = {"__pycache__/",   "*.pyc",        "*.pyo", ".venv/",
                                           ".pytest_cache/", ".ruff_cache/", "python"};
    make_tree("r5");
    add("r5", ".gitignore", "/build/\n*.o\n");
    passes("r5");
    for (size_t i = 0; i < sizeof patterns / sizeof patterns[0]; i++) {
        char content[64];
        Test_Check(Com_Format(content, sizeof content, "/build/\n%s\n", patterns[i]),
                   "the text fits its buffer");
        add("r5", ".gitignore", content);
        refused("r5", "Python pattern in .gitignore: .gitignore");
    }

    make_tree("r6");
    add("r6", ".github/workflows/ci.yml", "name: ci\n");
    passes("r6");
    add("r6", "cmake/game.cmake", "find_package(Python3 COMPONENTS Interpreter)\n");
    refused("r6", "Python3 in CMake or workflows: cmake/game.cmake");
    add("r6", "cmake/game.cmake", "x\n");
    add("r6", ".github/workflows/ci.yml", "name: ci\n  run: apt-get install -y python3\n");
    refused("r6", "Python3 in CMake or workflows: .github/workflows/ci.yml");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0 && getcwd(home, sizeof home) != nullptr,
               "the work folder opens");
    Test_Check(remove("r2/.github/workflows/extra.yml") == 0 || errno == ENOENT,
               "the file is removed");
    Test_Check(remove("r2/tools/ci/format-pending") == 0 || errno == ENOENT, "the file is removed");
    check_entries();
    check_languages();
    check_python_mentions();
    return EXIT_SUCCESS;
}
