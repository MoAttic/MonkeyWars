/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Formatted text into a buffer of the caller, which says whether all of it fit. A cut never splits a letter. */
#ifndef COM_FORMAT_H
#define COM_FORMAT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

/**
 * Gives the length of the UTF-8 character a byte starts.
 * @param first The byte.
 * @return 1 to 4, and 1 for a byte that starts none.
 */
static inline size_t Com_LetterLength(unsigned char first)
{
    if (first < 0xC0U)
        return 1;
    if (first < 0xE0U)
        return 2;
    return first < 0xF0U ? 3 : 4;
}

/**
 * Takes the start of a character whose end was cut off the end of a text.
 * @param text The text.
 * @param length Its bytes up to the cut.
 * @return The bytes without such a start.
 */
static inline size_t Com_WholeLetters(const char *text, size_t length)
{
    for (size_t back = 1; back <= 3 && back <= length; ++back) {
        const unsigned char byte = (unsigned char)text[length - back];
        if ((byte & 0xC0U) != 0x80U)
            return Com_LetterLength(byte) > back ? length - back : length;
    }
    return length;
}

/**
 * Formats text into a buffer. A text too long for it is cut behind a whole letter and still ends in NUL.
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
    const bool whole = length >= 0 && (size_t)length < capacity;
    if (length >= 0 && !whole && capacity > 0)
        out[Com_WholeLetters(out, capacity - 1)] = '\0';
    return whole;
}

/**
 * Formats a line that is shown or logged. One too long for its buffer is cut behind a whole letter, which stderr names with
 * the format.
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
    if (length >= 0 && (size_t)length < capacity)
        return;
    if (length >= 0)
        out[Com_WholeLetters(out, capacity - 1)] = '\0';
    (void)fprintf(stderr, "text: \"%s\" is cut to %zu bytes\n", format, capacity);
}

#endif
