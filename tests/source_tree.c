/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "source_tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Defined in the unit cmake/test_source_tree.cmake writes, the one unit that differs between worktrees. */
extern const char Test_SourceRoot[];

enum { SOURCE_PATHS = 64, SOURCE_PATH_ROOM = 1024 };

const char *Test_SourcePath(const char *relative)
{
    static char paths[SOURCE_PATHS][SOURCE_PATH_ROOM];
    static size_t count;
    char path[SOURCE_PATH_ROOM];
    const int length = snprintf(path, sizeof path, "%s/%s", Test_SourceRoot, relative);
    if (length < 0 || (size_t)length >= sizeof path) {
        (void)fprintf(stderr, "FAIL: the source path of %s does not fit\n", relative);
        exit(EXIT_FAILURE);
    }
    for (size_t i = 0; i < count; i++)
        if (strcmp(paths[i], path) == 0)
            return paths[i];
    if (count == SOURCE_PATHS) {
        (void)fprintf(stderr, "FAIL: no room for the source path of %s\n", relative);
        exit(EXIT_FAILURE);
    }
    memcpy(paths[count], path, (size_t)length + 1);
    return paths[count++];
}
