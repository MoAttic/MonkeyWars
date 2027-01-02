/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one reader of UTF-8 text in MonkeyWars.
 *
 * A name or a label is stored as UTF-8 and passes through unchanged, as motech/utf8.h has it. Code that needs its letters
 * reads them here, one code point at a time. What a font draws for a letter is com_letters.h and what a Controller Pak keeps
 * of a name is com_pakname.h. No other file reads the bytes of a MoTechUtf8 (tests/utf8_readers).
 */
#ifndef COM_UTF8_H
#define COM_UTF8_H

#include <stdint.h>
#include <string.h>

#include "com_format.h"
#include "motech/utf8.h"

/** What a byte that belongs to no character reads as. No character has this number. */
constexpr uint32_t COM_UTF8_BROKEN = UINT32_MAX;

/** The most bytes of one character. */
constexpr size_t COM_UTF8_MOST = 4;

/**
 * Reads the next code point of text that may be broken, such as a file name.
 * @param bytes The text.
 * @param size Its bytes, more than *at.
 * @param at The place to read, moved behind the code point.
 * @return The code point, or COM_UTF8_BROKEN for one byte that starts no whole character.
 */
static inline uint32_t Com_Utf8Next(const char *bytes, size_t size, size_t *at)
{
    const unsigned char *const text = (const unsigned char *)bytes + *at;
    if (text[0] != '\0' && text[0] < 0x80U) { /* ASCII is whole by itself */
        ++*at;
        return text[0];
    }
    const size_t length = Com_LetterLength(text[0]);
    if (length > size - *at || !motech_utf8_valid(bytes + *at, length)) {
        ++*at;
        return COM_UTF8_BROKEN;
    }
    *at += length;
    uint32_t code = length == 1 ? text[0] : text[0] & (0x7FU >> length);
    for (size_t i = 1; i < length; ++i)
        code = code << 6U | (text[i] & 0x3FU);
    return code;
}

/**
 * Reads the next code point of a logical string.
 * @param text The string.
 * @param at The place to read, moved behind the code point.
 * @param code Receives the code point.
 * @return False at the end of the string, and nothing is read then.
 */
static inline bool Com_Utf8Take(MoTechUtf8 text, size_t *at, uint32_t *code)
{
    if (*at >= text.utf8_size)
        return false;
    *code = Com_Utf8Next(text.utf8_bytes, text.utf8_size, at);
    return true;
}

/**
 * Writes a code point.
 * @param code A code point that Com_Utf8Next can return, but COM_UTF8_BROKEN.
 * @param out Receives its bytes, with no end mark.
 * @return Their count.
 */
static inline size_t Com_Utf8Put(uint32_t code, char out[COM_UTF8_MOST])
{
    if (code < 0x80U) {
        out[0] = (char)code;
        return 1;
    }
    size_t length = 2;
    if (code >= 0x800U)
        length = code < 0x10000U ? 3 : 4;
    for (size_t i = length - 1; i > 0; --i, code >>= 6U)
        out[i] = (char)(0x80U | (code & 0x3FU));
    out[0] = (char)(0xF00U >> length | code);
    return length;
}

/**
 * Counts the bytes of a text that fit a room without cutting a character.
 * @param text The text.
 * @param most The room in bytes, without an end mark.
 * @return The bytes, at most most.
 */
static inline size_t Com_Utf8Fit(const char *text, size_t most)
{
    const size_t length = strlen(text);
    return length <= most ? length : Com_WholeLetters(text, most);
}

/**
 * Takes every colon out of a text and leaves one space where two or more then meet.
 * @param text The text, changed in place.
 */
static inline void Com_Utf8Uncolon(char *text)
{
    char *to = text;
    for (const char *from = text; *from != '\0'; ++from) {
        const bool doubled = *from == ' ' && to != text && to[-1] == ' ';
        if (*from != ':' && !doubled)
            *to++ = *from;
    }
    *to = '\0';
}

/**
 * Turns the text of somebody else into a caption: the small letters of ASCII into capitals and each control character into a
 * question mark, since one of them marks a keycap. Every other character stays as it is.
 * @param text The text, changed in place.
 */
static inline void Com_Utf8Caption(char *text)
{
    for (; *text != '\0'; ++text) {
        const unsigned char byte = (unsigned char)*text;
        if (byte >= 'a' && byte <= 'z')
            *text = (char)(byte - 'a' + 'A');
        else if (byte < ' ' || byte == 0x7F)
            *text = '?';
    }
}

#endif
