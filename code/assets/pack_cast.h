/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The characters that the additive packs bring, numbered for the game.
 */
#ifndef PACK_CAST_H
#define PACK_CAST_H

#include <stddef.h>

#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pack characters take numbers from PACK_CHARACTER_FIRST on. A player record holds 1 plus the place in 16 bits, which
 * gives PACK_CHARACTER_LAST. */
enum { PACK_CHARACTER_FIRST = 64, PACK_CHARACTER_LAST = PACK_CHARACTER_FIRST + UINT16_MAX - 1, PACK_PORTRAIT_FIRST = 10000 };
/* All characters of all additive packs in one row, by pack id and then by their order in pack.json. */
size_t Pack_CastCount(void);
const Pack_Character *Pack_CastAt(size_t index);
const Pack_Character *Pack_CastByNumber(int number); /* null for a cartridge number */
int Pack_CastFind(const char *name);                 /* the number of "<pack>:<id>", -1 for none and in a pack that is off */
const char *Pack_CastName(int number);               /* null for none */
/* Tells whether a menu may offer the character of a place: it loads, it is no body for bosses alone, and Pack_EntryOpen lets it
 * be chosen. */
bool Pack_CastOpen(size_t index);
/* Hides a character that does not load, with the reason on stderr. It keeps its number, and no menu offers it. */
void Pack_CastHide(int number, const char *why);

#ifdef __cplusplus
}
#endif

#endif
