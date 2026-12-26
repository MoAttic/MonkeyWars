/* SPDX-License-Identifier: GPL-3.0-or-later */
/* C library calls of a test whose failure must stop the test. */
#ifndef TEST_TEXT_H
#define TEST_TEXT_H
#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#include "test_check.h"

/** Formats text as vsnprintf does. The text must fit whole. */
static inline void Test_TextList(char *out, size_t size, const char *format, va_list values) {
    const int length = vsnprintf(out, size, format, values);
    Test_Check(length >= 0 && (size_t)length < size, "a text of the test fits its buffer");
}

/** Formats text as snprintf does. The text must fit whole. */
__attribute__((format(printf, 3, 4))) static inline void Test_Text(char *out, size_t size,
                                                                   const char *format, ...) {
    va_list values;
    va_start(values, format);
    Test_TextList(out, size, format, values);
    va_end(values);
}

/** Closes a file, which writes what it still holds. */
static inline void Test_Close(FILE *file) {
    Test_Check(fclose(file) == 0, "a file of the test closes");
}

/** Writes out what a file, or every file for a null, still holds. */
static inline void Test_Flush(FILE *file) {
    Test_Check(fflush(file) == 0, "a file of the test is written out");
}

/** Removes a file, which may be gone already. */
static inline void Test_Remove(const char *path) {
    Test_Check(remove(path) == 0 || errno == ENOENT, "a file of the test is removed");
}
#endif
