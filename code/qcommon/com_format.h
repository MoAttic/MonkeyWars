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

#endif
