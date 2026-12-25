/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the numbers and names of pack characters (assets/pack_cast.h) over packs that the test fakes. */
#include "assets/pack_cast.h"

#include <stdio.h>
#include <string.h>

#include "tests/test_check.h"

static Pack_Character scouts[1] = {{.pack = "fixture", .id = "scout"}};
static Pack_Character many[PACK_CAST_MAX];
static Pack_Additive packs[2];
static size_t pack_count;

size_t Pack_AdditiveCount(void)
{
    return pack_count;
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < pack_count ? &packs[index] : nullptr;
}

int main(void)
{
    Test_Check(!Pack_CastCount() && !Pack_CastAt(0) && !Pack_CastName(PACK_CHARACTER_FIRST) &&
                   Pack_CastFind("fixture:scout") == -1,
               "no pack, no cast");
    for (int i = 0; i < PACK_CAST_MAX; ++i) {
        (void)snprintf(many[i].pack, sizeof many[i].pack, "spare");
        (void)snprintf(many[i].id, sizeof many[i].id, "hand%d", i);
    }
    packs[0] = (Pack_Additive){.id = "fixture", .characters = scouts, .character_count = 1};
    packs[1] = (Pack_Additive){.id = "spare", .characters = many, .character_count = 2};
    pack_count = 2;
    Test_Check(Pack_CastCount() == 3 && Pack_CastAt(0) == &scouts[0] && Pack_CastAt(2) == &many[1] && !Pack_CastAt(3),
               "one row by pack");
    Test_Check(Pack_CastByNumber(64) == &scouts[0] && Pack_CastByNumber(65) == &many[0] && !Pack_CastByNumber(0) &&
                   !Pack_CastByNumber(63) && !Pack_CastByNumber(-1) && !Pack_CastByNumber(67),
               "numbers from 64");
    const char *first = Pack_CastName(64);
    Test_Check(first && !strcmp(first, "fixture:scout") && !strcmp(Pack_CastName(66), "spare:hand1") &&
                   !strcmp(first, "fixture:scout") && !Pack_CastName(1),
               "names stand beside each other");
    Test_Check(Pack_CastFind("spare:hand0") == 65 && Pack_CastFind("fixture:scout") == 64 &&
                   Pack_CastFind("fixture:hand0") == -1 && Pack_CastFind("scout") == -1 && Pack_CastFind(nullptr) == -1,
               "found by name");
    packs[1].character_count = PACK_CAST_MAX;
    Test_Check(Pack_CastCount() == PACK_CAST_MAX && Pack_CastByNumber(PACK_CHARACTER_LIMIT - 1) == &many[58] &&
                   !Pack_CastByNumber(PACK_CHARACTER_LIMIT) && !Pack_CastAt(PACK_CAST_MAX),
               "the row ends at number 123");
    return 0;
}
