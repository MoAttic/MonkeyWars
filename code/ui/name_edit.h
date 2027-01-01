/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The letters of a player name while it is typed, for Player Select and for the rename of Content Options.
 *
 * A name is held in UTF-8 in COM_PAKNAME_TEXT bytes with its end mark, and the cursor counts its letters from 0. Every letter is one
 * that a pak can keep (qcommon/com_pakname.h) and a name has at most COM_PAKNAME_LETTERS of them.
 */
#ifndef UI_NAME_EDIT_H
#define UI_NAME_EDIT_H

#include <stddef.h>
#include <stdint.h>

#include "qcommon/com_pakname.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The last place of a name. */
static constexpr int NAME_EDIT_LAST = (int)COM_PAKNAME_LETTERS - 1;

/**
 * Starts from a name that is there. A name of the cartridge with more letters than a new one may have is cut.
 * @param name Receives the name.
 * @param from The name that is there.
 * @return The cursor: the place after the last letter, or the last place of a name that is full.
 */
int NameEdit_Begin(char name[COM_PAKNAME_TEXT], const char *from);

/**
 * Gives the letter at a place.
 * @param name The name.
 * @param cursor The place.
 * @return Its code point, or 0 for a place after the last letter.
 */
uint32_t NameEdit_Letter(const char name[COM_PAKNAME_TEXT], int cursor);

/**
 * Turns the letter at the cursor. A place after the last letter starts at A.
 * @param name The name.
 * @param cursor The place.
 * @param delta Plus one for the next letter of the order, minus one for the one before.
 * @param has Tells what the font that draws the name has. A letter it lacks is not offered.
 * @param font The font.
 */
void NameEdit_Turn(char name[COM_PAKNAME_TEXT], int cursor, int delta, Com_FontHas has, const void *font);

/**
 * Moves the cursor one place inside the letters and the one place after them.
 * @param name The name.
 * @param cursor The place, changed in place.
 * @param delta Below zero for left, else right.
 */
void NameEdit_Walk(const char name[COM_PAKNAME_TEXT], int *cursor, int delta);

/**
 * Moves the cursor one place over the whole room of a name. A place never visited starts at A.
 * @param name The name.
 * @param cursor The place, changed in place.
 * @param delta Below zero for left, else right.
 */
void NameEdit_Move(char name[COM_PAKNAME_TEXT], int *cursor, int delta);

/**
 * Types a letter at the cursor and moves on, up to the last place.
 * @param name The name.
 * @param cursor The place, changed in place.
 * @param letter A letter of the order.
 */
void NameEdit_Type(char name[COM_PAKNAME_TEXT], int *cursor, uint32_t letter);

/**
 * Takes back the letter at the cursor and all after it, or the one before when the cursor stands after the last letter.
 * @param name The name.
 * @param cursor The place, changed in place.
 */
void NameEdit_Erase(char name[COM_PAKNAME_TEXT], int *cursor);

/**
 * Drops the spaces at the end.
 * @param name The name.
 * @return The bytes that are left, 0 for a name with no letter.
 */
size_t NameEdit_Trim(char name[COM_PAKNAME_TEXT]);

#ifdef __cplusplus
}
#endif

#endif
