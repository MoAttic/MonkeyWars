/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The stable compiler environment of every target, including custom original-unit steps: the launcher
 * cmake/source_view.cmake puts before each compile.
 *
 *   build_env [--source-view SOURCE BINARY] PROGRAM [ARGUMENT...]
 *
 * --source-view names every source path argument through BINARY/.src, a link to SOURCE that
 * cmake/source_view.cmake makes. In BINARY, where Ninja runs each compile, that path and every path of
 * the build tree are relative. So one compile command, and the line markers of its preprocessed
 * text, read the same from every worktree and build directory, and any compiler cache shares them.
 * Every locale category is dropped, without a platform list. */
#include "host_checked.h"
#include "host_run.h"

#include <string.h>
#include <sys/stat.h>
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
    if (strncmp(path, folder, length) != 0)
        return nullptr;
    if (path[length] != '/' && path[length] != '\0')
        return nullptr;
    return path + length;
}

/** The length of the include option that a path is joined to, 0 for an argument that is a path. */
static size_t include_option(const char *argument) {
    static const char *const options[] = {"-idirafter", "-isystem", "-iquote", "-I"};
    for (size_t i = 0; i < sizeof options / sizeof *options; i++)
        if (strncmp(argument, options[i], strlen(options[i])) == 0)
            return strlen(options[i]);
    return 0;
}

/** True when the process runs in folder, by whatever name either is reached. */
static bool runs_in(const char *folder) {
    struct stat here;
    struct stat there;
    if (stat(".", &here) != 0 || stat(folder, &there) != 0)
        return false;
    return here.st_dev == there.st_dev && here.st_ino == there.st_ino;
}

/** The argument as the compiler reads it: a source path, alone or joined to an include option, goes
 * through the link. With inside, the process runs in binary and paths below it are relative. */
static char *through_view(char *argument, const char *source, const char *binary, bool inside) {
    const size_t option = include_option(argument);
    const char *path = argument + option;
    /* The build tree first: it may lie inside the source tree. */
    const char *rest = below(path, binary);
    bool built = false;
    if (rest != nullptr)
        built = option > 0 || *rest == '/';
    if (built && !inside)
        return argument;
    if (!built)
        rest = below(path, source);
    if (rest == nullptr)
        return argument;
    if (option == 0 && *rest == '\0')
        return argument;
    const char *folder = built ? "." : ".src";
    if (built && *rest == '/') {
        folder = "";
        rest++;
    }
    const size_t room = strlen(argument) + strlen(binary) + sizeof "/.src";
    const char *root = binary;
    const char *slash = "/";
    if (inside) {
        root = "";
        slash = "";
    }
    char *named = malloc(room);
    Host_Require(named != nullptr && Com_Format(named, room, "%.*s%s%s%s%s", (int)option, argument,
                                                root, slash, folder, rest),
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
    const bool inside = view && runs_in(argv[3]);
    for (int i = first; view && i < argc; i++)
        argv[i] = through_view(argv[i], argv[2], argv[3], inside);
    Host_Replace(argv + first);
    (void)fprintf(stderr, "build_env: cannot run %s\n", argv[first]);
    return 127;
}
