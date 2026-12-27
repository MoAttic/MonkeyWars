/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one package version rule. The deb, the tarball, the loose installer, the Windows zip and the
 * release tag of a build all carry this version, so each later main build ranks above the one
 * before it under dpkg --compare-versions. tagged build (HEAD is the release tag v<version>): the
 * tag's own version, for example 1.0.0. untagged build: <base>+<count>.g<sha7>, count = commits
 * since the nearest release tag (v*) that HEAD contains. no release tag in HEAD's history:
 * <base>+<count>.g<sha7>, count = every commit HEAD contains. The count rises with every commit on
 * main. The sha only keeps two builds of one count apart, so a commit time is not used: a rebase or
 * a commit with an old author date can put a later main head at an earlier time, and a clock set
 * wrong breaks the order, while the count never goes down on a linear main. A release (1.0.0) ranks
 * above every untagged build of its prerelease (1.0.0~beta.1+<count>.g<sha7>) because "~" sorts
 * below the end of the string. A shallow clone has no count: the rule stops with a message, it
 * never guesses.
 *
 *   package_version <checkout> <base> <override>
 *
 * A non empty override (a tagged run) wins over git. Prints "version=" and "deb=" lines. */
#include "host_git.h"

#include <regex.h>

enum { VERSION_ROOM = 256 };

/** True when text matches the extended expression. */
static bool matches(const char *text, const char *expression, regmatch_t *groups, size_t count) {
    regex_t compiled;
    Host_Require(regcomp(&compiled, expression, REG_EXTENDED) == 0, "the expression compiles");
    const bool found = regexec(&compiled, text, count, groups, 0) == 0;
    regfree(&compiled);
    return found;
}

/** The first line git prints for the command in the checkout, or false when git fails. */
static bool git_line(const char *source, char *const command[], char line[VERSION_ROOM]) {
    char *arguments[16] = {(char *)"git", (char *)"-C", (char *)source};
    size_t used = 3;
    for (size_t i = 0; command[i] != nullptr; i++) {
        Host_Require(used + 1 < sizeof arguments / sizeof *arguments, "the git command fits");
        arguments[used++] = command[i];
    }
    size_t length = 0;
    char *text = Host_Output(arguments, nullptr, &length);
    if (text == nullptr)
        return false;
    text[strcspn(text, "\n")] = '\0';
    const bool fits = Com_Format(line, VERSION_ROOM, "%s", text);
    free(text);
    return fits;
}

/** The version git gives the checkout. False with a message when it cannot be known. */
static bool from_git(const char *source, const char *base, char version[VERSION_ROOM]) {
    char shallow[VERSION_ROOM];
    char *const is_shallow[] = {(char *)"rev-parse", (char *)"--is-shallow-repository", nullptr};
    if (!git_line(source, is_shallow, shallow)) {
        (void)fprintf(
            stderr,
            "package version: %s is not a git checkout. The version needs the commit count "
            "since the release tag. Build from a checkout, or pass "
            "-DRAGE_PACKAGE_VERSION=<version> for a tagged release.\n",
            source);
        return false;
    }
    if (strcmp(shallow, "true") == 0) {
        (void)fprintf(
            stderr,
            "package version: %s is a shallow clone, so the commit count since the release "
            "tag is unknown and the build will not guess it. Run git fetch --unshallow "
            "--tags, then build again.\n",
            source);
        return false;
    }
    char reachable[VERSION_ROOM];
    char *const tags[] = {(char *)"tag",    (char *)"--merged", (char *)"HEAD",
                          (char *)"--list", (char *)"v[0-9]*",  nullptr};
    if (!git_line(source, tags, reachable)) {
        (void)fprintf(stderr, "package version: cannot read the release tags of %s\n", source);
        return false;
    }
    if (*reachable == '\0') {
        char count[VERSION_ROOM];
        char sha[VERSION_ROOM];
        char *const all[] = {(char *)"rev-list", (char *)"--count", (char *)"HEAD", nullptr};
        char *const head[] = {(char *)"rev-parse", (char *)"--short=7", (char *)"HEAD", nullptr};
        if (!git_line(source, all, count) || !git_line(source, head, sha)) {
            (void)fprintf(stderr, "package version: cannot count the commits of %s\n", source);
            return false;
        }
        (void)fprintf(stderr,
                      "package version: no release tag in the history of HEAD, counting all %s "
                      "commits\n",
                      count);
        return Com_Format(version, VERSION_ROOM, "%s+%s.g%s", base, count, sha);
    }
    char described[VERSION_ROOM];
    char *const describe[] = {
        (char *)"describe", (char *)"--tags",  (char *)"--long", (char *)"--abbrev=7",
        (char *)"--match",  (char *)"v[0-9]*", (char *)"HEAD",   nullptr};
    regmatch_t part[4];
    if (!git_line(source, describe, described) ||
        !matches(described, "^v(.+)-([0-9]+)-g([0-9a-f]+)$", part, 4)) {
        (void)fprintf(stderr, "package version: cannot describe HEAD of %s from its release tag\n",
                      source);
        return false;
    }
    for (int i = 1; i < 4; i++)
        described[part[i].rm_eo] = '\0';
    const char *count = described + part[2].rm_so;
    if (strcmp(count, "0") == 0)
        return Com_Format(version, VERSION_ROOM, "%s", described + part[1].rm_so);
    return Com_Format(version, VERSION_ROOM, "%s+%s.g%s", base, count, described + part[3].rm_so);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        (void)fputs("usage: package_version <checkout> <base> <override>\n", stderr);
        return 2;
    }
    const char *override = argv[3];
    char version[VERSION_ROOM];
    if (*override != '\0') {
        if (!matches(override, "^[0-9]+[.][0-9]+[.][0-9]+([-+~][0-9A-Za-z.+~-]+)?$", nullptr, 0) ||
            !Com_Format(version, sizeof version, "%s", override)) {
            (void)fprintf(stderr,
                          "package version: override '%s' is not <major>.<minor>.<patch> with an "
                          "optional -, + or ~ suffix\n",
                          override);
            return EXIT_FAILURE;
        }
    } else if (!from_git(argv[1], argv[2], version)) {
        return EXIT_FAILURE;
    }
    /* Debian orders a prerelease before its release only with "~". */
    char deb[VERSION_ROOM];
    Host_Require(Com_Format(deb, sizeof deb, "%s", version), "the version fits");
    regmatch_t release[2];
    if (matches(deb, "^([0-9]+[.][0-9]+[.][0-9]+)-.+$", release, 2))
        deb[release[1].rm_eo] = '~';
    Host_Require(printf("version=%s\ndeb=%s\n", version, deb) > 0 && fflush(stdout) == 0,
                 "the version is printed");
    return EXIT_SUCCESS;
}
