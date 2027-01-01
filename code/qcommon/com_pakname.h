/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The name of a player as a Controller Pak keeps it.
 *
 * The game knows a player by a logical string in UTF-8. A player record of the pak has COM_PAKNAME_BYTES bytes for the name, one
 * for each letter, in the letters of the cartridge. This contract is the one way between the two:
 *
 *   byte            letter
 *   0               the end of the name, and every byte behind it
 *   space to @      the same character of ASCII
 *   A to Z          the same character of ASCII
 *   a to x          the accented letter of that slot (com_letters.h)
 *   any other       none, and the name is damaged
 *
 * Every name that encodes reads back as the same string. Every record that reads encodes to the same bytes, but for slot v: it
 * draws Ú like slot q, and Ú is written as q. A letter with no byte is refused and never changed into another, so a player always
 * gets the name that was typed. A record whose name fills all its bytes reads, as the cartridge has it, and the name entry keeps
 * the last byte for the end mark.
 */
#ifndef COM_PAKNAME_H
#define COM_PAKNAME_H

#include "com_letters.h"
#include "motech/status.h"

/** The name bytes of a player record. */
constexpr size_t COM_PAKNAME_BYTES = 8;

/** The most letters of a new name. */
constexpr size_t COM_PAKNAME_LETTERS = 7;

/** The bytes that hold any name of a record as UTF-8 with its end mark. No letter of a pak takes more than two. */
constexpr size_t COM_PAKNAME_TEXT = COM_PAKNAME_BYTES * 2 + 1;

/**
 * Gives the letter of a name byte.
 * @param byte The byte, not the end mark.
 * @return Its code point, or 0 for a byte no letter has.
 */
static inline uint32_t Com_PakNameLetter(uint8_t byte)
{
    const bool mark = byte >= ' ' && byte <= '@';
    const bool capital = byte >= 'A' && byte <= 'Z';
    return mark || capital ? byte : Com_SlotLetter(byte);
}

/**
 * Finds the name byte of a letter.
 * @param letter The code point.
 * @return The byte, or 0 for a letter that a pak cannot keep.
 */
static inline uint8_t Com_PakNameByte(uint32_t letter)
{
    const bool plain = letter <= 'Z' && Com_PakNameLetter((uint8_t)letter) == letter;
    return (uint8_t)(plain ? letter : Com_SlotOf(letter));
}

/**
 * Writes a name into the bytes of a player record.
 * @param name The name.
 * @param out Receives COM_PAKNAME_BYTES bytes, those behind the name 0. A refused name writes nothing.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no letters or nowhere to write, MOTECH_ERR_FULL for more than COM_PAKNAME_LETTERS
 *         letters, or MOTECH_ERR_FORMAT for a letter that a pak cannot keep.
 */
static inline int Com_PakNameEncode(MoTechUtf8 name, uint8_t out[COM_PAKNAME_BYTES])
{
    uint8_t bytes[COM_PAKNAME_BYTES] = {0};
    size_t count = 0, at = 0;
    for (uint32_t letter = 0; Com_Utf8Take(name, &at, &letter); ++count) {
        if (count == COM_PAKNAME_LETTERS)
            return MOTECH_ERR_FULL;
        bytes[count] = Com_PakNameByte(letter);
        if (bytes[count] == 0)
            return MOTECH_ERR_FORMAT;
    }
    if (count == 0 || !out)
        return MOTECH_ERR_INVALID;
    memcpy(out, bytes, sizeof bytes);
    return MOTECH_OK;
}

/**
 * Reads the name of a player record.
 * @param bytes COM_PAKNAME_BYTES bytes of the record.
 * @param out Receives the name as UTF-8 with its end mark, empty for a free record and for a damaged name.
 * @return MOTECH_OK, or MOTECH_ERR_FORMAT for a damaged name.
 */
static inline int Com_PakNameDecode(const uint8_t bytes[COM_PAKNAME_BYTES], char out[COM_PAKNAME_TEXT])
{
    size_t length = 0;
    memset(out, 0, COM_PAKNAME_TEXT);
    for (size_t i = 0; i < COM_PAKNAME_BYTES && bytes[i] != 0; ++i) {
        const uint32_t letter = Com_PakNameLetter(bytes[i]);
        if (letter == 0) {
            memset(out, 0, COM_PAKNAME_TEXT);
            return MOTECH_ERR_FORMAT;
        }
        length += Com_Utf8Put(letter, out + length);
    }
    return MOTECH_OK;
}

/**
 * Gives the letter after or before one in the order of the name entry: A to Z, the space, the marks and digits of ASCII up to @,
 * the accented letters of the slots, then A again. Ú comes once. A letter the font cannot draw is passed by.
 * @param letter A letter of the order.
 * @param delta Plus one for the next, minus one for the one before.
 * @param has Tells what the font has.
 * @param font The font.
 * @return The letter, or A for one outside the order and for a font that has no letter of it.
 */
static inline uint32_t Com_PakNameStep(uint32_t letter, int delta, Com_FontHas has, const void *font)
{
    /* The places of the order: 26 capitals, then the marks, then the slots. */
    static constexpr int CAPITALS = 26, MARKS = '@' - ' ' + 1, PLACES = CAPITALS + (int)COM_SLOT_COUNT + MARKS;
    const int byte = Com_PakNameByte(letter);
    if (byte == 0)
        return 'A';
    int place = byte - 'A';
    if (byte >= (int)COM_SLOT_FIRST)
        place = CAPITALS + MARKS + byte - (int)COM_SLOT_FIRST;
    else if (byte <= '@')
        place = CAPITALS + byte - ' ';
    for (int tried = 0; tried < PLACES; ++tried) {
        place = (place + (delta < 0 ? PLACES - 1 : 1)) % PLACES;
        int next = 'A' + place;
        if (place >= CAPITALS + MARKS)
            next = (int)COM_SLOT_FIRST + place - CAPITALS - MARKS;
        else if (place >= CAPITALS)
            next = ' ' + place - CAPITALS;
        const uint32_t found = Com_PakNameLetter((uint8_t)next);
        if (Com_PakNameByte(found) == next && has(font, found)) /* slot v is passed by, since slot q draws the same letter */
            return found;
    }
    return 'A';
}

#endif
