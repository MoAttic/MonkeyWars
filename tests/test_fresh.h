/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A case that needs untouched statics is one CTest entry, so it starts in a process of its own. Its
 * result goes into a file, and a later entry that requires that fixture reads the files and
 * compares them. */
#ifndef TEST_FRESH_H
#define TEST_FRESH_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static inline void Test_FreshFail(const char *what, const char *path) {
    (void)fprintf(stderr, "FAIL: %s: %s\n", what, path);
    exit(EXIT_FAILURE);
}

/** Writes the result of this process. */
static inline void Test_FreshWrite(const char *path, const void *bytes, size_t size) {
    FILE *file = fopen(path, "wb");
    if (!file || fwrite(bytes, 1, size, file) != size || fclose(file) != 0)
        Test_FreshFail("the result is written", path);
}

/** Reads the result of another process, exactly size bytes, and keeps it for another check. */
static inline void Test_FreshPeek(const char *path, void *bytes, size_t size) {
    FILE *file = fopen(path, "rb");
    if (!file || fread(bytes, 1, size, file) != size || fgetc(file) != EOF || fclose(file) != 0)
        Test_FreshFail("the result of the other process reads", path);
}

/** Takes the result of another process: exactly size bytes, and the file is gone after, so no later
 * check reads it. */
static inline void Test_FreshRead(const char *path, void *bytes, size_t size) {
    Test_FreshPeek(path, bytes, size);
    if (remove(path) != 0)
        Test_FreshFail("the result of the other process is taken", path);
}

#endif
