/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The stable compiler environment of every target, including custom original-unit steps: the launcher
 * cmake/ccache.cmake puts before each compile.
 *
 *   build_env [--source-view SOURCE BINARY] PROGRAM [ARGUMENT...]
 *
 * --source-view names every source path argument through BINARY/.src, a link to SOURCE that
 * cmake/ccache.cmake makes, so one compile command reads the same from every worktree and build
 * directory. Every locale category is dropped, without a platform list. */
#include "host_checked.h"
#include "host_run.h"

#include <string.h>
#include <unistd.h>

extern char **environ;

/** Drops LANGUAGE and every LC_ variable, and pins LANG. */
static void stable_locale(void) {
    for (char **at = environ; *at != nullptr;) {
        const char *end = strchr(*at, '=');
        if (strncmp(*at, "LC_", 3) != 0 || end == nullptr) {
            at++;
            continue;
        }
        char name[256];
        Host_Require(Com_Format(name, sizeof name, "%.*s", (int)(end - *at), *at), "a name fits");
        Host_Require(unsetenv(name) == 0, "a locale variable is dropped");
        at = environ;
    }
    Host_Require(unsetenv("LANGUAGE") == 0 && setenv("LANG", "en_US.UTF-8", 1) == 0,
                 "the language is set");
}

/** The rest of path below folder, with its slash, "" for folder itself, or NULL outside it. */
static const char *below(const char *path, const char *folder) {
    const size_t length = strlen(folder);
    if (strncmp(path, folder, length) != 0 || (path[length] != '/' && path[length] != '\0'))
        return nullptr;
    return path + length;
}

/** The argument as the compiler reads it: a source path, alone or after -I, goes through the link. */
static char *through_view(char *argument, const char *source, const char *binary) {
    const bool include = strncmp(argument, "-I", 2) == 0;
    const char *path = argument + (include ? 2 : 0);
    /* A build directory inside the source tree already has the same relative paths everywhere. */
    const char *built = below(path, binary);
    if (built != nullptr && (include || *built == '/'))
        return argument;
    const char *rest = below(path, source);
    if (rest == nullptr || (!include && *rest == '\0'))
        return argument;
    const size_t room = strlen(binary) + strlen(rest) + sizeof "-I/.src";
    char *named = malloc(room);
    Host_Require(named != nullptr &&
                     Com_Format(named, room, "%s%s/.src%s", include ? "-I" : "", binary, rest),
                 "a path is named");
    return named;
}

int main(int argc, char **argv) {
    const bool view = argc > 1 && strcmp(argv[1], "--source-view") == 0;
    const int first = view ? 4 : 1;
    if (argc <= first) {
        (void)fputs("usage: build_env [--source-view SOURCE BINARY] PROGRAM [ARGUMENT...]\n", stderr);
        return 2;
    }
    stable_locale();
    for (int i = first; view && i < argc; i++)
        argv[i] = through_view(argv[i], argv[2], argv[3]);
    Host_Replace(argv + first);
    (void)fprintf(stderr, "build_env: cannot run %s\n", argv[first]);
    return 127;
}
