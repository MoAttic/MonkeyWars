/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Formatted text into a buffer of the caller, which says whether all of it fit. */
#ifndef COM_FORMAT_H
#define COM_FORMAT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

/**
 * Formats text into a buffer. A text too long for it is cut and still ends in NUL.
 * @param out The buffer.
 * @param capacity Its size in bytes.
 * @param format A printf format.
 * @return True when the whole text fit.
 */
[[gnu::format(printf, 3, 4)]] static inline bool Com_Format(char *out, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    return length >= 0 && (size_t)length < capacity;
}

/**
 * Formats a line that is shown or logged. One too long for its buffer is cut, which stderr names with the format.
 * @param out The buffer.
 * @param capacity Its size in bytes, 0 for a caller that wants no text.
 * @param format A printf format.
 */
[[gnu::format(printf, 3, 4)]] static inline void Com_Text(char *out, size_t capacity, const char *format, ...)
{
    if (capacity == 0)
        return;
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    if (length < 0 || (size_t)length >= capacity)
        (void)fprintf(stderr, "text: \"%s\" is cut to %zu bytes\n", format, capacity);
}

#endif
