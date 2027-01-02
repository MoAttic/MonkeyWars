/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What MonkeyWars does with UTF-8 text beside reading it.
 *
 * A name or a label is stored as UTF-8 and passes through unchanged, as motech/utf8.h has it. MoTech decodes every text. The
 * letters of a MoTechUtf8 are taken here, one code point at a time. What a font draws for a letter is com_letters.h and what a Controller Pak keeps
 * of a name is com_pakname.h. No other file reads the bytes of a MoTechUtf8 (tests/utf8_readers).
 */
#ifndef COM_UTF8_H
#define COM_UTF8_H

#include <stdint.h>
#include <string.h>

#include "com_format.h"
#include "motech/utf8.h"

/** The most bytes of one character. */
constexpr size_t COM_UTF8_MOST = 4;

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
    *code = motech_utf8_next(text.utf8_bytes, text.utf8_size, at);
    return true;
}

/**
 * Writes a code point.
 * @param code The code point of a character, so never MOTECH_UTF8_BROKEN.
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
