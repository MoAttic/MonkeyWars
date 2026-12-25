/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_file.c: user folders, folder creation, whole file reads and the atomic replace of a write.
 * sys has no folder listing of its own, so the tree it wrote is read back through SDL and sorted
 * here. */
#include "sys/sys_local.h"
#include "test_check.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { LARGEST = 65537 };

static uint8_t pattern[LARGEST], back[LARGEST + 1];

static int by_name(const void *left, const void *right) {
    return strcmp(*(const char *const *)left, *(const char *const *)right);
}

static void digest_tree(Run *run, const char *root, int expected) {
    int count = 0;
    char **names = SDL_GlobDirectory(root, NULL, 0, &count);
    Test_Check(names != NULL && count == expected,
               "the tree holds what was written and nothing else");
    qsort((void *)names, (size_t)count, sizeof *names, by_name);
    Digest_Number(run, (uint64_t)count);
    for (int i = 0; i < count; ++i)
        Digest_Text(run, names[i]);
    SDL_free((void *)names);
}

static void expect_file(Run *run, const char *path, const void *bytes, size_t length) {
    size_t size = SIZE_MAX;
    memset(back, run->poison, sizeof back);
    Test_Check(Sys_ReadFile(path, back, sizeof back, &size) && size == length,
               "the file reads whole");
    Test_Check(!length || !memcmp(back, bytes, length), "the bytes are the ones written");
    Test_Check(back[length] == run->poison, "nothing is written past the file");
    Digest_Number(run, size);
    Digest_Bytes(run, back, size);

    void *loaded = Sys_LoadFile(path, LARGEST, &size);
    Test_Check((loaded != NULL) == (length != 0) && size == length,
               "an empty file has nothing to load");
    Test_Check(!length || !memcmp(loaded, bytes, length), "the loaded bytes are the ones written");
    Sys_Free(loaded);
}

static void expect_unreadable(Run *run, const char *path) {
    size_t size = SIZE_MAX;
    memset(back, run->poison, 16);
    Test_Check(!Sys_ReadFile(path, back, 16, &size) && size == 0 && back[0] == run->poison,
               "a refused read changes no byte and reports no size");
    size = SIZE_MAX;
    Test_Check(!Sys_LoadFile(path, LARGEST, &size) && size == 0, "a refused load reports no size");
}

static void folders(void) {
    Test_Check(!Sys_CreateDirectory(NULL) && !Sys_CreateDirectory(""), "no folder name");
    Test_Check(Sys_CreateDirectory("tree/b/c") && Sys_CreateDirectory("tree/b/c") &&
                   Sys_CreateDirectory("tree/a"),
               "nested folders are made once or again");
    Test_Check(Sys_WriteFile("plain", "x", 1), "a plain file");
    Test_Check(!Sys_CreateDirectory("plain") && !Sys_CreateDirectory("plain/under"),
               "a file is no folder");
    Test_Check(unlink("plain") == 0, "the plain file goes");
}

static void round_trips(Run *run) {
    static const size_t lengths[] = {0, 1, 1337, 4095, 4096, 4097, LARGEST};
    for (size_t i = 0; i < sizeof lengths / sizeof *lengths; ++i) {
        Test_Check(Sys_WriteFile("tree/zulu", pattern, lengths[i]), "written");
        expect_file(run, "tree/zulu", pattern, lengths[i]);
    }
    /* A shorter write leaves no tail of the longer one. */
    Test_Check(Sys_WriteFile("tree/zulu", pattern + 7, 419), "rewritten shorter");
    expect_file(run, "tree/zulu", pattern + 7, 419);
    Test_Check(truncate("tree/zulu", 37) == 0, "cut on disk");
    expect_file(run, "tree/zulu", pattern + 7, 37);
    size_t size = SIZE_MAX;
    memset(back, run->poison, 37);
    Test_Check(!Sys_ReadFile("tree/zulu", back, 36, &size) && size == 0 && back[0] == run->poison,
               "one byte short");
    Test_Check(!Sys_LoadFile("tree/zulu", 36, &size) && size == 0, "over the load bound");
    Test_Check(!Sys_ReadFile("tree/zulu", back, 37, NULL) && !Sys_LoadFile("tree/zulu", 37, NULL),
               "no size out");
    Test_Check(!Sys_ReadFile("tree/zulu", NULL, 37, &size), "no buffer");
    Test_Check(!Sys_WriteFile("tree/zulu", NULL, 1) && !Sys_WriteFile(NULL, "x", 1) &&
                   !Sys_WriteFile("", "x", 1),
               "no bytes or no path");
}

static void replace_is_atomic(Run *run) {
    /* A second name of the old file keeps the old bytes: the write made a new file and renamed it
     * over. */
    Test_Check(Sys_WriteFile("tree/a/keep", "old", 3) && link("tree/a/keep", "tree/a/held") == 0,
               "an old file");
    Test_Check(Sys_WriteFile("tree/a/keep", "newer", 5), "replaced");
    expect_file(run, "tree/a/keep", "newer", 5);
    expect_file(run, "tree/a/held", "old", 3);
    Test_Check(unlink("tree/a/held") == 0, "the second name goes");

    Test_Check(Sys_WriteFile("tree/a/keep.tmp", "stale", 5) &&
                   Sys_WriteFile("tree/a/keep", "fresh", 5),
               "a temporary file left behind does not stop the next write");
    Test_Check(access("tree/a/keep.tmp", F_OK) != 0, "no temporary file stays");

    Test_Check(mkdir("tree/a/keep.tmp", 0700) == 0, "the temporary name is taken");
    Test_Check(!Sys_WriteFile("tree/a/keep", "lost", 4), "the write is refused");
    expect_file(run, "tree/a/keep", "fresh", 5);
    Test_Check(rmdir("tree/a/keep.tmp") == 0, "the temporary name is free");

    Test_Check(!Sys_WriteFile("tree/b", "x", 1), "a folder is not replaced by a file");
    Test_Check(access("tree/b.tmp", F_OK) != 0 && access("tree/b/c", F_OK) == 0,
               "the refusal leaves no trace");
}

static void missing_paths(Run *run) {
    static char long_path[SYS_PATH_SIZE + 16];
    memset(long_path, 'a', sizeof long_path - 1);
    Test_Check(!Sys_WriteFile(long_path, "x", 1), "a path past the path size");
    Test_Check(!Sys_WriteFile("missing/file", "x", 1) && access("missing", F_OK) != 0,
               "no parent folder");
    expect_unreadable(run, "missing");
    expect_unreadable(run, "missing/file");
    expect_unreadable(run, "tree/b");
    expect_unreadable(run, long_path);
    expect_unreadable(run, NULL);
}

static void user_folders(Run *run) {
    Test_Env("RECOMPLAUNCHER_DATA", "user///");
    Test_Check(Sys_PathsInit("sys-determinism"), "the user folders are made");
    Digest_Text(run, Sys_UserPath(SYS_PATH_DATA));
    Digest_Text(run, Sys_UserPath(SYS_PATH_CONFIG));
    static const int no_kinds[] = {2, -1};
    for (size_t i = 0; i < sizeof no_kinds / sizeof *no_kinds; ++i) {
        Sys_PathKind kind;
        _Static_assert(sizeof kind == sizeof no_kinds[i], "a path kind is an int");
        memcpy(&kind, &no_kinds[i], sizeof kind);
        Test_Check(!Sys_UserPath(kind), "no other kind of folder");
    }
    Test_Check(!Sys_PathsInit("") && !Sys_UserPath(SYS_PATH_DATA) && !Sys_UserPath(SYS_PATH_CONFIG),
               "a refusal leaves no path");

    Test_Env("RECOMPLAUNCHER_DATA", NULL);
    Test_Env("XDG_DATA_HOME", "relative");
    Test_Env("HOME", "also-relative");
    Test_Check(!Sys_PathsInit("sys-determinism") && access("relative", F_OK) != 0,
               "relative base folders are refused");
    Sys_PathsShutdown();
    Test_Check(rmdir("user/config") == 0 && rmdir("user") == 0, "the user folders go");
}

void Scenario_Files(Run *run) {
    for (size_t i = 0; i < sizeof pattern; ++i)
        pattern[i] = (uint8_t)(i * 31u + i / 419u);
    folders();
    round_trips(run);
    replace_is_atomic(run);
    missing_paths(run);
    digest_tree(run, "tree", 5);
    user_folders(run);
    Test_Check(unlink("tree/zulu") == 0 && unlink("tree/a/keep") == 0 && rmdir("tree/a") == 0 &&
                   rmdir("tree/b/c") == 0 && rmdir("tree/b") == 0 && rmdir("tree") == 0,
               "the tree goes");
    SDL_Quit();
}
