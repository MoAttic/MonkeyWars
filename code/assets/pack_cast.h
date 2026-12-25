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

enum { PACK_CHARACTER_FIRST = 64, PACK_CHARACTER_LIMIT = 124, PACK_CAST_MAX = 60, PACK_PORTRAIT_FIRST = 10000 };
/* All characters of all additive packs in one row, by pack id and then by their order in pack.json. */
size_t Pack_CastCount(void);
const Pack_Character *Pack_CastAt(size_t index);
const Pack_Character *Pack_CastByNumber(int number); /* null for a cartridge number */
int Pack_CastFind(const char *name);                 /* the number of "<pack>:<id>", -1 for none */
const char *Pack_CastName(int number);               /* null for none */

#ifdef __cplusplus
}
#endif

#endif
