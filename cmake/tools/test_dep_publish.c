/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The dependency publisher over a faked cmake and git. The Host_Run linked here writes what an
 * extraction would and records each git command, so no program starts. */
#include "tool_test.h"

#define main dep_publish_main
#include "dep_publish.c"
#undef main

static const char *extracts; /* names separated by spaces, a trailing slash makes a folder */
static bool fails;
static char ran[1024];
static char root[PATH_ROOM];

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(out == stdout && errors == nullptr, "the programs speak to the configure");
    size_t used = strlen(ran);
    for (int i = 0; arguments[i] != nullptr; i++) {
        Test_Check(Com_Format(ran + used, sizeof ran - used, "%s ", arguments[i]), "a command fits");
        used += strlen(ran + used);
    }
    Test_Check(Com_Format(ran + used, sizeof ran - used, "\n"), "a command fits");
    if (strcmp(arguments[0], "cmake") != 0)
        return !fails;
    char names[256];
    Test_Check(Com_Format(names, sizeof names, "%s", extracts), "names fit");
    for (char *name = strtok(names, " "); name != nullptr; name = strtok(nullptr, " ")) {
        const size_t length = strlen(name);
        if (name[length - 1] == '/') {
            name[length - 1] = '\0';
            tool_test_folder(name);
        } else {
            tool_test_text(name, name);
        }
    }
    return !fails;
}

/** A path below the work folder. The text lasts for the next seven calls. */
static char *at(const char *name) {
    static char paths[8][PATH_ROOM];
    static unsigned next;
    char *path = paths[next++ % 8];
    Test_Check(Com_Format(path, PATH_ROOM, "%s/%s", root, name), "a path fits");
    return path;
}

static int tool(int count, const char *const words[]) {
    int status = 0;
    (void)tool_test_errors(dep_publish_main, count, (char **)words, at("said"), &status);
    return status;
}

static int lay(const char *what, const char *stage, const char *dir) {
    extracts = what;
    const char *const words[] = {"dep_publish", "archive", "dep",   "/pinned.tar",
                                 at(stage),     at(dir),   "cmake", nullptr};
    return tool(7, words);
}

static bool exists(const char *name) {
    return access(at(name), F_OK) == 0;
}

static int rename_tree(const char *from, const char *dir) {
    const char *const words[] = {"dep_publish", "publish", "dep", at(from), at(dir), nullptr};
    return tool(5, words);
}

static void fetched(const char *repo, const char *want, int status) {
    ran[0] = '\0';
    const char *const words[] = {"dep_publish", "fetch", repo, "pin", "/dir", "git", nullptr};
    Test_Check(tool(6, words) == status && strcmp(ran, want) == 0, want);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(realpath(argv[1], root) != nullptr, "the work folder resolves");
    Test_Check(nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0, "an earlier run is cleared");
    tool_test_folder(root);

    ran[0] = '\0';
    Test_Check(lay("glew-2.2.0/", "stage-one", "deps/glew") == 0 && exists("deps/glew") &&
                   !exists("stage-one/x/glew-2.2.0") && exists("stage-one/x") &&
                   strcmp(ran, "cmake -E tar xf /pinned.tar \n") == 0,
               "one top directory becomes the dependency directory");
    Test_Check(lay("x64/ x86/ readme.txt", "stage-many", "deps/mesa") == 0 &&
                   exists("deps/mesa/x64") && exists("deps/mesa/x86") &&
                   exists("deps/mesa/readme.txt"),
               "several top entries sit inside the dependency");
    Test_Check(lay("only.txt", "stage-file", "deps/file") == 0 && exists("deps/file/only.txt"),
               "a single top file sits inside the dependency");
    Test_Check(lay("", "stage-empty", "deps/empty") == EXIT_FAILURE && !exists("deps/empty"),
               "an empty archive is refused");
    fails = true;
    Test_Check(lay("a/", "stage-broken", "deps/broken") == EXIT_FAILURE && !exists("deps/broken"),
               "a failed extraction is refused");
    fails = false;

    tool_test_folder(at("late"));
    tool_test_text(at("late/mark"), "late\n");
    tool_test_folder(at("deps/raced"));
    tool_test_text(at("deps/raced/mark"), "first\n");
    Test_Check(rename_tree("late", "deps/raced") == 0 && !exists("late") && exists("deps/raced/mark"),
               "the first tree stays and the late one goes");
    Test_Check(rename_tree("no-such-tree", "deps/gone") == EXIT_FAILURE && !exists("deps/gone"),
               "a failed rename with no finished tree is refused");

    fetched("https://sources.invalid/lib.git",
            "git init --quiet /dir \n"
            "git -C /dir fetch --quiet --depth 1 https://sources.invalid/lib.git pin \n"
            "git -C /dir -c advice.detachedHead=false checkout --quiet FETCH_HEAD \n",
            EXIT_SUCCESS);
    fetched("/origin",
            "git clone --quiet /origin /dir \n"
            "git -C /dir -c advice.detachedHead=false checkout --quiet pin \n",
            EXIT_SUCCESS);
    fails = true;
    fetched("/origin", "git clone --quiet /origin /dir \n", EXIT_FAILURE);

    const char *const words[] = {"dep_publish", "publish", nullptr};
    Test_Check(tool(2, words) == 2, "a wrong command is refused");
    return 0;
}
