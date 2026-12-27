/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the tests of the host tools share. A test includes the tool's source with its main renamed
 * and, where the tool calls exit, with that trapped, so every case runs in the test process. */
#ifndef TOOL_TEST_H
#define TOOL_TEST_H
#include "test_check.h"

#include <setjmp.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static inline void tool_test_write(const char *path, const void *bytes, size_t length) {
    FILE *file = fopen(path, "wb");
    Test_Check(file != nullptr, path);
    Test_Check(fwrite(bytes, 1, length, file) == length && fclose(file) == 0, path);
}

static inline void tool_test_text(const char *path, const char *text) {
    tool_test_write(path, text, strlen(text));
}

static inline void tool_test_folder(const char *path) {
    struct stat found;
    Test_Check(mkdir(path, 0700) == 0 || (stat(path, &found) == 0 && S_ISDIR(found.st_mode)), path);
}

/** Runs a tool's main with its error output in the file at path, which must not move with the tool,
 * and returns that text. The text lasts until the next call. */
static inline const char *tool_test_errors(int (*tool)(int, char **), int argc, char **argv,
                                           const char *path, int *status) {
    static char text[8192];
    const int kept = dup(STDERR_FILENO);
    FILE *errors = fopen(path, "w+");
    Test_Check(kept >= 0 && errors != nullptr && dup2(fileno(errors), STDERR_FILENO) >= 0, path);
    *status = tool(argc, argv);
    Test_Check(fflush(stderr) == 0 && dup2(kept, STDERR_FILENO) >= 0 && close(kept) == 0, path);
    Test_Check(fseek(errors, 0, SEEK_SET) == 0, path);
    text[fread(text, 1, sizeof text - 1, errors)] = '\0';
    Test_Check(fclose(errors) == 0, path);
    return text;
}
#endif
