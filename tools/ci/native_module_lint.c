/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Newly written native modules under code/ carry one build with no VERSION_* compile split and no
 * big-endian legacy macro. Only files added by the commits in CI_COMMITS (default: everything since
 * the merge base with the trunk) are checked, so the old files that still hold such splits stay as
 * they are until they are rewritten.
 *
 * Usage: native_module_lint ROOT   the checkout to check */
#include "host_git.h"

#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define VERSION_SPLIT "(^|[^A-Za-z0-9_])VERSION_[A-Z0-9_]+"
#define BIG_ENDIAN_MACRO                                                                           \
    "(^|[^A-Za-z0-9_])(__BIG_ENDIAN__|__ORDER_BIG_ENDIAN__|_MIPSEB|__MIPSEB|__MIPSEB__|[A-Z0-9_]*" \
    "BIG_?ENDIAN"                                                                                  \
    "[A-Z0-9_]*)([^A-Za-z0-9_]|$)"

enum { DIRECTIVE, SPLIT, BIG, DEFINITION, PATTERNS };

static regex_t patterns[PATTERNS];

static bool matches(int pattern, const char *line) {
    return regexec(&patterns[pattern], line, 0, nullptr, 0) == 0;
}

static bool ends_with(const char *path, const char *suffix) {
    const size_t length = strlen(path);
    const size_t tail = strlen(suffix);
    return length >= tail && strcmp(path + length - tail, suffix) == 0;
}

static bool is_source(const char *path) {
    static const char *const suffixes[] = {".c", ".h", ".cc", ".cpp", ".hpp"};
    for (size_t i = 0; i < sizeof suffixes / sizeof *suffixes; i++)
        if (ends_with(path, suffixes[i]))
            return true;
    return false;
}

static bool is_build_file(const char *path) {
    return ends_with(path, "/CMakeLists.txt") || ends_with(path, ".cmake");
}

/** True for a regular source or build file under code/. */
static bool is_judged(const char *path, bool source) {
    struct stat found;
    if (strncmp(path, "code/", strlen("code/")) != 0)
        return false;
    if (!source && !is_build_file(path))
        return false;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode);
}

/** True when the line of a source or build file splits the build. */
static bool splits(const char *line, bool source) {
    if (!source)
        return matches(DEFINITION, line) && matches(SPLIT, line);
    if (!matches(DIRECTIVE, line))
        return false;
    return matches(SPLIT, line) || matches(BIG, line);
}

/** Names each line of one added file that splits the build. False when there is such a line or it
 * cannot be read. */
static bool check_file(const char *path) {
    const bool source = is_source(path);
    if (!is_judged(path, source))
        return true;
    FILE *file = fopen(path, "r");
    if (file == nullptr) {
        (void)fprintf(stderr, "native-module-lint: %s: cannot be read\n", path);
        return false;
    }
    bool clean = true;
    char *line = nullptr;
    size_t room = 0;
    for (int number = 1; getline(&line, &room, file) >= 0; number++) {
        line[strcspn(line, "\n")] = '\0';
        if (splits(line, source)) {
            (void)fprintf(stderr, "native-module-lint: %s:%d:%s\n", path, number, line);
            clean = false;
        }
    }
    free(line);
    return fclose(file) == 0 && clean;
}

static int lint(void) {
    bool clean = true;
    const bool read = Git_EachAddedPath("native-module-lint", check_file, &clean);
    if (!clean)
        (void)fprintf(
            stderr,
            "native-module-lint: a new native module under code/ must not split on VERSION_* or a "
            "big-endian legacy macro\n");
    if (!read || !clean)
        return EXIT_FAILURE;
    (void)puts("native-module-lint: ok");
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    static const char *const expressions[PATTERNS] = {"^[[:space:]]*#", VERSION_SPLIT,
                                                      BIG_ENDIAN_MACRO,
                                                      "(compile_definitions|add_definitions|-D)"};
    if (argc != 2 || chdir(argv[1]) != 0) {
        (void)fprintf(stderr, "usage: native_module_lint ROOT\n");
        return EXIT_FAILURE;
    }
    int compiled = 0;
    while (compiled < PATTERNS &&
           regcomp(&patterns[compiled], expressions[compiled], REG_EXTENDED | REG_NOSUB) == 0)
        compiled++;
    const int status = compiled == PATTERNS ? lint() : EXIT_FAILURE;
    while (compiled > 0)
        regfree(&patterns[--compiled]);
    return status;
}
