/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The row of pack characters. It is read from the accepted packs on each call, so it cannot grow stale. */
#include "assets/pack_cast.h"

#include <string.h>

#include "assets/pack_unlock.h"

/* How many characters the last number that a record holds can name. */
enum { ROW_MOST = PACK_CHARACTER_LAST - PACK_CHARACTER_FIRST + 1 };

size_t Pack_CastCount(void)
{
    size_t count = 0;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) count += Pack_AdditiveAt(p)->character_count;
    return count < ROW_MOST ? count : ROW_MOST;
}

const Pack_Character *Pack_CastAt(size_t index)
{
    for (size_t p = 0; index < ROW_MOST && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (index < pack->character_count) return &pack->characters[index];
        index -= pack->character_count;
    }
    return nullptr;
}

bool Pack_CastOpen(size_t index)
{
    for (size_t p = 0; index < ROW_MOST && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (index < pack->character_count)
            return Pack_CharacterOffered(&pack->characters[index]) &&
                   Pack_EntryOpen(pack, PACK_LIST_CHARACTERS, pack->characters[index].id);
        index -= pack->character_count;
    }
    return false;
}

const Pack_Character *Pack_CastByNumber(int number)
{
    return number < PACK_CHARACTER_FIRST ? nullptr : Pack_CastAt((size_t)(number - PACK_CHARACTER_FIRST));
}

const char *Pack_CastName(int number)
{
    const Pack_Character *character = Pack_CastByNumber(number);
    return character ? character->name : nullptr;
}

int Pack_CastFind(const char *name)
{
    if (!name) return -1;
    int number = PACK_CHARACTER_FIRST;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        for (size_t i = 0; i < pack->character_count && number <= PACK_CHARACTER_LAST; ++i, ++number)
            if (!pack->off && !strcmp(pack->characters[i].name, name)) return number;
    }
    return -1;
}

void Pack_CastHide(int number, const char *why)
{
    const Pack_Character *character = Pack_CastByNumber(number);
    if (character) Pack_EntryHide(character->pack, PACK_LIST_CHARACTERS, character->id, why);
}
