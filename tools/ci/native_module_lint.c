/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Newly written native modules under code/ carry one build with no VERSION_* compile split and no
 * big-endian legacy macro. Only files added by the commits in CI_COMMITS (default: everything since
 * the merge base with the trunk) are checked, so the old files that still hold such splits stay as
 * they are until they are rewritten.
 *
 * Usage: native_module_lint ROOT   the checkout to check */
#include "host_run.h"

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

/** What git prints for the arguments, ended by a NUL, or nullptr when it fails. The caller frees
 * it. */
static char *git_output(char *const arguments[], FILE *errors, size_t *length) {
    FILE *out = tmpfile();
    if (out == nullptr)
        return nullptr;
    char *text = nullptr;
    if (Host_Run(arguments, out, errors) && fseek(out, 0, SEEK_END) == 0) {
        const long size = ftell(out);
        if (size >= 0 && fseek(out, 0, SEEK_SET) == 0)
            text = calloc((size_t)size + 1, 1);
        if (text != nullptr && fread(text, 1, (size_t)size, out) != (size_t)size) {
            free(text);
            text = nullptr;
        }
        *length = (size_t)size;
    }
    (void)fclose(out);
    return text;
}

/** The merge base with the first trunk ref, else the commit before HEAD. */
static char *merge_base(void) {
    size_t length = 0;
    char *const refs[] = {(char *)"git",
                          (char *)"for-each-ref",
                          (char *)"--format=%(refname)",
                          (char *)"refs/remotes/*/main",
                          (char *)"refs/heads/main",
                          nullptr};
    char *trunk = git_output(refs, nullptr, &length);
    if (trunk == nullptr)
        return nullptr;
    trunk[strcspn(trunk, "\n")] = '\0';
    char *base = nullptr;
    FILE *ignored = tmpfile();
    if (*trunk != '\0' && ignored != nullptr) {
        char *const merge[] = {(char *)"git", (char *)"merge-base", (char *)"HEAD", trunk, nullptr};
        base = git_output(merge, ignored, &length);
    }
    if (base == nullptr && ignored != nullptr) {
        char *const before[] = {(char *)"git", (char *)"rev-parse", (char *)"HEAD~1", nullptr};
        base = git_output(before, ignored, &length);
    }
    if (ignored != nullptr)
        (void)fclose(ignored);
    free(trunk);
    return base;
}

/** The commits to check: CI_COMMITS, else every commit since the merge base. The caller frees them.
 */
static char *commits_to_check(void) {
    const char *named = getenv("CI_COMMITS");
    if (named != nullptr && *named != '\0')
        return strdup(named);
    char *base = merge_base();
    if (base == nullptr) {
        (void)fprintf(
            stderr, "native-module-lint: no CI_COMMITS and no trunk ref to find the merge base\n");
        return nullptr;
    }
    base[strcspn(base, "\n")] = '\0';
    char range[256];
    (void)snprintf(range, sizeof range, "%s..HEAD", base);
    free(base);
    size_t length = 0;
    char *const list[] = {(char *)"git", (char *)"rev-list", (char *)"--no-merges", range, nullptr};
    return git_output(list, nullptr, &length);
}

static bool matches(int pattern, const char *line) {
    return regexec(&patterns[pattern], line, 0, nullptr, 0) == 0;
}

static bool ends_with(const char *path, const char *suffix) {
    const size_t length = strlen(path);
    const size_t tail = strlen(suffix);
    return length >= tail && strcmp(path + length - tail, suffix) == 0;
}

static bool is_source(const char *path) {
    return ends_with(path, ".c") || ends_with(path, ".h") || ends_with(path, ".cc") ||
           ends_with(path, ".cpp") || ends_with(path, ".hpp");
}

static bool is_build_file(const char *path) {
    return ends_with(path, "/CMakeLists.txt") || ends_with(path, ".cmake");
}

/** Names each line of one added file that splits the build. False when there is such a line or it
 * cannot be read. */
static bool check_file(const char *path) {
    struct stat found;
    const bool source = is_source(path);
    if (strncmp(path, "code/", strlen("code/")) != 0 || (!source && !is_build_file(path)) ||
        stat(path, &found) != 0 || !S_ISREG(found.st_mode))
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
        const bool hit =
            source ? matches(DIRECTIVE, line) && (matches(SPLIT, line) || matches(BIG, line))
                   : matches(DEFINITION, line) && matches(SPLIT, line);
        if (hit) {
            (void)fprintf(stderr, "native-module-lint: %s:%d:%s\n", path, number, line);
            clean = false;
        }
    }
    free(line);
    return fclose(file) == 0 && clean;
}

/** Checks the files one commit adds. A moved file is not a new one, so git is given no path filter.
 */
static bool check_commit(char *commit, bool *clean) {
    size_t length = 0;
    char *const arguments[] = {(char *)"git",
                               (char *)"diff-tree",
                               (char *)"-r",
                               (char *)"-M",
                               (char *)"-z",
                               (char *)"--no-commit-id",
                               (char *)"--name-only",
                               (char *)"--diff-filter=A",
                               commit,
                               nullptr};
    char *added = git_output(arguments, nullptr, &length);
    if (added == nullptr) {
        (void)fprintf(stderr, "native-module-lint: git cannot read the commit %s\n", commit);
        return false;
    }
    for (const char *path = added; path < added + length; path += strlen(path) + 1)
        *clean = check_file(path) && *clean;
    free(added);
    return true;
}

static int lint(void) {
    char *commits = commits_to_check();
    if (commits == nullptr)
        return EXIT_FAILURE;
    bool read = true;
    bool clean = true;
    char *rest = nullptr;
    for (char *commit = strtok_r(commits, " \t\n", &rest); read && commit != nullptr;
         commit = strtok_r(nullptr, " \t\n", &rest))
        read = check_commit(commit, &clean);
    free(commits);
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
