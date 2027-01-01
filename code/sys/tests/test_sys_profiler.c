/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A profiler run over the real plugin: it makes a run folder of its own, takes a zone and a frame and writes them out. */
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <string.h>

#include "sys/sys_profiler.h"
#include "test_check.h"
#include "qcommon/com_format.h"

/** A function that the compiler keeps, so that the run times it. Nothing here tells the profiler of it. */
[[gnu::noinline]] static void timed_work(void) {
    for (volatile int i = 0; i < 1000; ++i) {
    }
}

/**
 * Finds a text in one file of the runs under a folder.
 *
 * @param root The user folder of the runs.
 * @param pattern The file, below the folder of the runs.
 * @param text The text to find.
 * @return True when a run holds it.
 */
static bool run_holds(const char *root, const char *pattern, const char *text) {
    char profile[2048];
    Com_Text(profile, sizeof profile, "%s/profile", root);
    int count = 0;
    char **runs = SDL_GlobDirectory(profile, pattern, 0, &count);
    bool found = false;
    for (int i = 0; runs && i < count; ++i) {
        char path[4096];
        Com_Text(path, sizeof path, "%s/%s", profile, runs[i]);
        size_t size = 0;
        char *spans = SDL_LoadFile(path, &size);
        found = found || (spans && strstr(spans, text));
        SDL_free(spans);
    }
    SDL_free((void *)runs);
    return found;
}

/**
 * Runs the profiler once and reads what it wrote.
 *
 * @param argc Argument count, two.
 * @param argv The program and its work folder.
 * @return Zero when every check holds.
 */
int main(int argc, char **argv) {
    Test_Check(argc == 2, "the test takes its work folder");
    char root[2048];
    Com_Text(root, sizeof root, "%s/run", argv[1]);

    Test_Check(Sys_ProfilerStart(nullptr, "test") == MOTECH_ERR_INVALID, "no user folder is refused");
    Sys_ProfilerStop();

    Test_Check(Sys_ProfilerStart(root, "test-version") == MOTECH_OK, "the run starts");
    MOTECH_PROFILE_BEGIN(zone, "Test Zone", MOTECH_PROFILE_TAG_GAME, MOTECH_PROFILE_WALL);
    timed_work();
    MOTECH_PROFILE_END(zone);
    MOTECH_PROFILE_FRAME_END();
    Sys_ProfilerStop();

    Test_Check(run_holds(root, "*/spans.jsonl", "test-version"), "the run names the build");
    Test_Check(run_holds(root, "*/calls.txt", " 1    timed_work\n"), "the call tree names a function inside its zone");
    puts("profiler: ok");
    return 0;
}
