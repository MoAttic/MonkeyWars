/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The row of pack characters. It is read from the accepted packs on each call, so it cannot grow stale. */
#include "assets/pack_cast.h"

#include <stdio.h>
#include <string.h>

/* The character at a place in the row, whatever the limit of the row. */
static const Pack_Character *at(size_t index)
{
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (index < pack->character_count) return &pack->characters[index];
        index -= pack->character_count;
    }
    return nullptr;
}

size_t Pack_CastCount(void)
{
    size_t count = 0;
    while (count < PACK_CAST_MAX && at(count)) ++count;
    return count;
}

const Pack_Character *Pack_CastAt(size_t index)
{
    return index < PACK_CAST_MAX ? at(index) : nullptr;
}

const Pack_Character *Pack_CastByNumber(int number)
{
    return number < PACK_CHARACTER_FIRST ? nullptr : Pack_CastAt((size_t)(number - PACK_CHARACTER_FIRST));
}

const char *Pack_CastName(int number)
{
    static char names[PACK_CAST_MAX][PACK_NAME_BYTES];
    const Pack_Character *character = Pack_CastByNumber(number);
    if (!character) return nullptr;
    char *name = names[number - PACK_CHARACTER_FIRST];
    (void)snprintf(name, PACK_NAME_BYTES, "%s:%s", character->pack, character->id);
    return name;
}

int Pack_CastFind(const char *name)
{
    if (!name) return -1;
    for (int number = PACK_CHARACTER_FIRST; number < PACK_CHARACTER_LIMIT; ++number) {
        const char *held = Pack_CastName(number);
        if (!held) break;
        if (!strcmp(held, name)) return number;
    }
    return -1;
}
