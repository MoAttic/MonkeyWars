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

/** Runs a tool's main with one of its output streams in the file at path, which must not move with
 * the tool, and fills text with what it wrote there. */
static inline void tool_test_capture(int (*tool)(int, char **), int argc, char **argv,
                                     const char *path, FILE *stream, char *text, size_t room,
                                     int *status) {
    Test_Check(fflush(stream) == 0, path);
    const int kept = dup(fileno(stream));
    FILE *file = fopen(path, "w+");
    Test_Check(kept >= 0 && file != nullptr && dup2(fileno(file), fileno(stream)) >= 0, path);
    *status = tool(argc, argv);
    Test_Check(fflush(stream) == 0 && dup2(kept, fileno(stream)) >= 0 && close(kept) == 0, path);
    Test_Check(fseek(file, 0, SEEK_SET) == 0, path);
    text[fread(text, 1, room - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, path);
}

/** The error output of one run of a tool. The text lasts until the next call. */
static inline const char *tool_test_errors(int (*tool)(int, char **), int argc, char **argv,
                                           const char *path, int *status) {
    static char text[8192];
    tool_test_capture(tool, argc, argv, path, stderr, text, sizeof text, status);
    return text;
}
#endif
