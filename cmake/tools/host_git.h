/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the host tools ask of git, all through Host_Run, so a unit test answers for it. */
#ifndef HOST_GIT_H
#define HOST_GIT_H
#include "host_checked.h"
#include "host_run.h"

#include <stdlib.h>
#include <string.h>

/** What a program prints for the arguments, ended by a NUL, or nullptr when it fails. The caller
 * frees it. */
static inline char *Host_Output(char *const arguments[], FILE *errors, size_t *length) {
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
    Host_Require(fclose(out) == 0, "the file closes");
    return text;
}

/** The merge base with the first trunk ref, else the commit before HEAD. */
static inline char *Git_MergeBase(void) {
    size_t length = 0;
    char *const refs[] = {(char *)"git",
                          (char *)"for-each-ref",
                          (char *)"--format=%(refname)",
                          (char *)"refs/remotes/*/main",
                          (char *)"refs/heads/main",
                          nullptr};
    char *trunk = Host_Output(refs, nullptr, &length);
    if (trunk == nullptr)
        return nullptr;
    trunk[strcspn(trunk, "\n")] = '\0';
    char *base = nullptr;
    FILE *ignored = tmpfile();
    if (*trunk != '\0' && ignored != nullptr) {
        char *const merge[] = {(char *)"git", (char *)"merge-base", (char *)"HEAD", trunk, nullptr};
        base = Host_Output(merge, ignored, &length);
    }
    if (base == nullptr && ignored != nullptr) {
        char *const before[] = {(char *)"git", (char *)"rev-parse", (char *)"HEAD~1", nullptr};
        base = Host_Output(before, ignored, &length);
    }
    if (ignored != nullptr)
        Host_Require(fclose(ignored) == 0, "the file closes");
    free(trunk);
    return base;
}

/** The commits a lint checks: CI_COMMITS, else every commit since the merge base. The caller frees
 * them. */
static inline char *Git_CommitsToCheck(const char *tool) {
    const char *named = getenv("CI_COMMITS");
    if (named != nullptr && *named != '\0') {
        return strdup(named);
    }
    char *base = Git_MergeBase();
    if (base == nullptr) {
        (void)fprintf(stderr, "%s: no CI_COMMITS and no trunk ref to find the merge base\n", tool);
        return nullptr;
    }
    base[strcspn(base, "\n")] = '\0';
    char range[256];
    Host_Require(Com_Format(range, sizeof range, "%s..HEAD", base), "the text fits its buffer");
    free(base);
    size_t length = 0;
    char *const list[] = {(char *)"git", (char *)"rev-list", (char *)"--no-merges", range, nullptr};
    return Host_Output(list, nullptr, &length);
}

/** The paths one commit adds, each ended by a NUL. A moved file is not a new one, so git is given
 * no path filter. */
static inline char *Git_AddedPaths(char *commit, size_t *length) {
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
    return Host_Output(arguments, nullptr, length);
}

/** Runs check over every path the commits to check add. False when git cannot name them. */
static inline bool Git_EachAddedPath(const char *tool, bool (*check)(const char *), bool *clean) {
    char *commits = Git_CommitsToCheck(tool);
    if (commits == nullptr)
        return false;
    bool read = true;
    char *rest = nullptr;
    for (char *commit = strtok_r(commits, " \t\n", &rest); read && commit != nullptr;
         commit = strtok_r(nullptr, " \t\n", &rest)) {
        size_t length = 0;
        char *added = Git_AddedPaths(commit, &length);
        if (added == nullptr) {
            (void)fprintf(stderr, "%s: git cannot read the commit %s\n", tool, commit);
            read = false;
            continue;
        }
        for (const char *path = added; path < added + length; path += strlen(path) + 1)
            *clean = check(path) && *clean;
        free(added);
    }
    free(commits);
    return read;
}
#endif
