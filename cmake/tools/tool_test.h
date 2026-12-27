/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the tests of the host tools share. A test includes the tool's source with its main renamed and, where the tool
 * calls exit, with that trapped, so every case runs in the test process. */
#ifndef TOOL_TEST_H
#define TOOL_TEST_H
#include "test_check.h"

#include <setjmp.h>
#include <string.h>
#include <sys/stat.h>

static inline void tool_test_write(const char *path, const void *bytes, size_t length) {
    FILE *file = fopen(path, "wb");
    Test_Check(file != nullptr, path);
    Test_Check(fwrite(bytes, 1, length, file) == length && fclose(file) == 0, path);
}

static inline void tool_test_text(const char *path, const char *text) { tool_test_write(path, text, strlen(text)); }

static inline void tool_test_folder(const char *path) {
    struct stat found;
    Test_Check(mkdir(path, 0700) == 0 || (stat(path, &found) == 0 && S_ISDIR(found.st_mode)), path);
}
#endif
