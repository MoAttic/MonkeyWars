/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Port format 1 check.
 *
 * Usage: format_check ROOT [--strict]   ROOT is the checkout. With --strict the rows listed in
 *                                       tools/ci/format-pending also fail, as release builds do. */
#include "host_checked.h"
#include "host_git.h"

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>

enum { LINE_ROOM = 4096 };

static bool failed;

static void bad(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    (void)fputs("format: ", stderr);
    (void)vfprintf(stderr, format, arguments);
    (void)fputc('\n', stderr);
    va_end(arguments);
    failed = true;
}

/** The reason format-pending gives for a path that has still to move. False when it is not listed.
 */
static bool pending(const char *path, char reason[LINE_ROOM]) {
    FILE *file = fopen("tools/ci/format-pending", "r");
    if (file == nullptr)
        return false;
    char line[LINE_ROOM];
    const size_t length = strlen(path);
    bool listed = false;
    while (!listed && fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        listed = strncmp(line, path, length) == 0 && line[length] == ' ';
    }
    Host_Require(fclose(file) == 0, "the file closes");
    if (listed)
        Host_Require(Com_Format(reason, LINE_ROOM, "%s", line + length + 1),
                     "the text fits its buffer");
    return listed;
}

static void check_required_paths(void) {
    static const char *const required[] = {
        "port.json",     "code/sys/",        "code/qcommon",     "code/renderer",
        "code/client",   "code/ui",          "packaging",        "code/game/g_public.h",
        "tests/install", "cmake/game.cmake", "tools/ci/check.sh"};
    char reason[LINE_ROOM];
    struct stat found;
    for (size_t i = 0; i < sizeof required / sizeof required[0]; i++)
        if (stat(required[i], &found) != 0 && !pending(required[i], reason))
            bad("missing %s", required[i]);
}

/** True when one line of port.json declares format 1. */
static bool declares_format(void) {
    FILE *file = fopen("port.json", "r");
    if (file == nullptr)
        return false;
    char line[LINE_ROOM];
    bool declared = false;
    while (!declared && fgets(line, sizeof line, file) != nullptr) {
        const char *at = strstr(line, "\"format\":");
        if (at == nullptr)
            continue;
        at += strlen("\"format\":");
        at += strspn(at, " ");
        declared = *at == '1';
    }
    Host_Require(fclose(file) == 0, "the file closes");
    return declared;
}

static bool is_one_of(const char *name, const char *const list[], size_t count) {
    for (size_t i = 0; i < count; i++)
        if (strcmp(name, list[i]) == 0)
            return true;
    return false;
}

/** Only the format's entries, dotfiles and the usual root files stand at the top. */
static bool check_top_level(bool strict) {
    static const char *const allowed[] = {
        "port.json", "recomplauncher.json", "code",           "packaging",    "tests",
        "tools",     "recordings",          "cmake",          "ci",           "docs",
        "wiki",      "Documentation",       "CMakeLists.txt", "LICENSE",      "CMakePresets.json",
        "README.md", "ROADMAP.md",          "SOURCES.md",     "PROVENANCE.md"};
    char *const list[] = {(char *)"git",         (char *)"ls-tree", (char *)"-z",
                          (char *)"--name-only", (char *)"HEAD",    nullptr};
    size_t length = 0;
    char *entries = Host_Output(list, nullptr, &length);
    if (entries == nullptr)
        return false;
    for (const char *entry = entries; entry < entries + length; entry += strlen(entry) + 1) {
        char reason[LINE_ROOM];
        if (*entry == '.' || is_one_of(entry, allowed, sizeof allowed / sizeof allowed[0]))
            continue;
        if (!pending(entry, reason)) {
            bad("unexpected top-level entry %s", entry);
            continue;
        }
        if (strict)
            bad("pending move not done: %s (%s)", entry, reason);
        (void)fprintf(stderr, "format: pending %s (%s)\n", entry, reason);
    }
    free(entries);
    return true;
}

static bool ends_with(const char *path, const char *suffix) {
    const size_t length = strlen(path);
    const size_t tail = strlen(suffix);
    if (length < tail)
        return false;
    for (size_t i = 0; i < tail; i++)
        if (tolower((unsigned char)path[length - tail + i]) != suffix[i])
            return false;
    return true;
}

/** The standard workflows only: ci.yml, the tag driven release.yml and the wiki mirror. */
static void check_workflows(void) {
    static const char *const standard[] = {"ci.yml", "release.yml", "wiki.yml"};
    DIR *folder = opendir(".github/workflows");
    if (folder == nullptr)
        return;
    for (struct dirent *entry = readdir(folder); entry != nullptr; entry = readdir(folder)) {
        const char *name = entry->d_name;
        const size_t length = strlen(name);
        const bool other = *name == '.' || length < 4 || strcmp(name + length - 4, ".yml") != 0;
        if (other || is_one_of(name, standard, sizeof standard / sizeof standard[0]))
            continue;
        char path[LINE_ROOM];
        char reason[LINE_ROOM];
        Host_Require(Com_Format(path, sizeof path, ".github/workflows/%s", name),
                     "the text fits its buffer");
        if (!pending(path, reason))
            bad("extra workflow %s", path);
    }
    (void)closedir(folder);
}

/** The names git printed, joined by spaces, or an empty text. The caller frees it. */
static char *joined(char *names, size_t length) {
    for (size_t i = 0; names != nullptr && i + 1 < length; i++)
        if (names[i] == '\0')
            names[i] = ' ';
    return names;
}

/** Refuses the files that git grep names. git exits with 1 when it names none. */
static void refuse_matches(char *const grep[], const char *what) {
    size_t length = 0;
    char *names = joined(Host_Output(grep, nullptr, &length), length);
    if (names != nullptr && *names != '\0')
        bad("%s: %s", what, names);
    free(names);
}

/** No cartridge bytes, and one language family: C, C++, CMake and shell with awk. */
static bool check_tracked_names(void) {
    static const char *const roms[] = {".z64", ".n64", ".v64"};
    static const char *const foreign[] = {
        ".java", ".kt", ".kts", ".gradle", ".groovy", ".js", ".mjs", ".cjs", ".ts",   ".tsx",
        ".rb",   ".pl", ".pm",  ".lua",    ".go",     ".rs", ".php", ".cs",  ".swift"};
    char *const list[] = {(char *)"git", (char *)"ls-files", (char *)"-z", nullptr};
    size_t length = 0;
    char *tracked = Host_Output(list, nullptr, &length);
    if (tracked == nullptr)
        return false;
    bool rom = false;
    for (const char *path = tracked; path < tracked + length; path += strlen(path) + 1) {
        for (size_t i = 0; i < sizeof roms / sizeof roms[0]; i++)
            rom = rom || ends_with(path, roms[i]);
        for (size_t i = 0; i < sizeof foreign / sizeof foreign[0]; i++)
            if (ends_with(path, foreign[i]))
                bad("foreign language file tracked: %s", path);
    }
    free(tracked);
    if (rom)
        bad("ROM image tracked");
    char *const python[] = {(char *)"git",  (char *)"ls-files",   (char *)"-z",
                            (char *)"*.py", (char *)".ruff.toml", nullptr};
    char *found = Host_Output(python, nullptr, &length);
    if (found == nullptr)
        return false;
    if (length > 0)
        bad("Python file tracked: %s", joined(found, length));
    free(found);
    return true;
}

static void check_tracked_text(void) {
    char *const python[] = {(char *)"git", (char *)"grep", (char *)"-l",          (char *)"-z",
                            (char *)"-I",  (char *)"-E",   (char *)"^#!.*python", nullptr};
    refuse_matches(python, "Python shebang tracked");
    char *const ignored[] = {
        (char *)"git", (char *)"grep",
        (char *)"-l",  (char *)"-z",
        (char *)"-I",  (char *)"-i",
        (char *)"-E",  (char *)"__pycache__|pyc|pyo|\\.venv|pytest|ruff|python",
        (char *)"--",  (char *)":(glob)**/.gitignore",
        nullptr};
    refuse_matches(ignored, "Python pattern in .gitignore");
    char *const build[] = {(char *)"git",
                           (char *)"grep",
                           (char *)"-l",
                           (char *)"-z",
                           (char *)"-I",
                           (char *)"-i",
                           (char *)"-E",
                           (char *)"python",
                           (char *)"--",
                           (char *)":(glob)**/CMakeLists.txt",
                           (char *)":(glob)**/*.cmake",
                           (char *)".github/workflows",
                           nullptr};
    refuse_matches(build, "Python3 in CMake or workflows");
    char *const foreign[] = {(char *)"git",
                             (char *)"grep",
                             (char *)"-l",
                             (char *)"-z",
                             (char *)"-I",
                             (char *)"-E",
                             (char *)"^#!.*(node|ruby|perl|lua|php|deno|bun)",
                             nullptr};
    refuse_matches(foreign, "foreign language shebang tracked");
}

int main(int argc, char **argv) {
    const bool strict = argc == 3 && strcmp(argv[2], "--strict") == 0;
    if (argc != 2 && !strict) {
        (void)fputs("usage: format_check ROOT [--strict]\n", stderr);
        return 2;
    }
    failed = false;
    char *const head[] = {(char *)"git",      (char *)"rev-parse", (char *)"-q",
                          (char *)"--verify", (char *)"HEAD",      nullptr};
    size_t length = 0;
    char *commit = chdir(argv[1]) == 0 ? Host_Output(head, nullptr, &length) : nullptr;
    if (commit == nullptr) {
        (void)fputs("format: not a git checkout with a commit\n", stderr);
        return EXIT_FAILURE;
    }
    free(commit);
    check_required_paths();
    if (!declares_format())
        bad("port.json: no \"format\": 1");
    bool read = check_top_level(strict);
    check_workflows();
    read = read && check_tracked_names();
    if (!read) {
        (void)fputs("format: git cannot list the checkout\n", stderr);
        return EXIT_FAILURE;
    }
    check_tracked_text();
    struct stat found;
    if (strict && stat("tools/ci/format-pending", &found) == 0 && found.st_size > 0)
        bad("tools/ci/format-pending is not empty");
    if (!failed)
        (void)puts("format: ok (format 1)");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
