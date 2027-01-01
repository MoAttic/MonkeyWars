/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LETTERS_H
#define INST_LETTERS_H
/**
 * @module A line of cartridge text as UTF-8. No byte of a cartridge alphabet passes this point.
 *
 * A line is in one of two alphabets. Most lines are Latin 1, with œ in the unused byte 0x9c. A line for the menu font is in capitals and
 * has each accented capital in the slot of a small letter (qcommon/com_letters.h), so ZURbCK is ZURÜCK. The translated cartridges also
 * keep English lines whose small letters are letters, such as CoNTRolleR pAK. A line is slot text when
 *   - each small letter outside a printf conversion is a slot that the language of the line uses. German uses Ä Ö Ü, French É À Ô and
 *     Italian À Ì, which stand at the end of a word alone,
 *   - it has as many capitals as slots or more, and
 *   - it is none of the six English lines of the German cartridge that look the same.
 * Any other line keeps its small letters. The rule was checked on every line of the menus and the messages of eu-x and de.
 */
#include <stddef.h>
#include <stdint.h>

/** The most bytes of UTF-8 that one byte of a cartridge line becomes. */
enum { INST_LETTERS_GROWTH = 2 };

/**
 * Turns a cartridge line into UTF-8.
 * @param language The language code of the line.
 * @param line The line.
 * @param size Its bytes.
 * @param out Receives the text with no end mark, INST_LETTERS_GROWTH bytes for each of the line at most.
 * @param places Places in the line, each replaced by the same place in the text, or NULL. One outside the line stays.
 * @param count How many places.
 * @return The bytes of the text.
 */
size_t inst_letters_utf8(const char *language, const uint8_t *line, size_t size, char *out, int *const places[], size_t count);

#endif
