/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the numbers and names of pack characters (assets/pack_cast.h) over packs that the test fakes. */
#include "assets/pack_cast.h"

#include <stdio.h>
#include <string.h>

#include "tests/test_check.h"

enum { MANY = 300 }; /* more than one byte numbers */
static Pack_Character scouts[1] = {{.pack = "fixture", .id = "scout", .name = "fixture:scout"}};
static Pack_Character many[MANY];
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

static int hides;

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why)
{
    Test_Check(!strcmp(pack, "spare") && list == PACK_LIST_CHARACTERS && !strcmp(id, "hand1") && !strcmp(why, "broken"),
               "the pack is told which character to hide");
    ++hides;
}

int main(void)
{
    Test_Check(!Pack_CastCount() && !Pack_CastAt(0) && !Pack_CastName(PACK_CHARACTER_FIRST) &&
                   Pack_CastFind("fixture:scout") == -1,
               "no pack, no cast");
    for (int i = 0; i < MANY; ++i) {
        Test_Check(snprintf(many[i].pack, sizeof many[i].pack, "spare") > 0 &&
                       snprintf(many[i].id, sizeof many[i].id, "hand%d", i) > 0 &&
                       snprintf(many[i].name, sizeof many[i].name, "spare:hand%d", i) > 0,
                   "a character is named");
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
    packs[0].off = true;
    Test_Check(Pack_CastFind("fixture:scout") == -1 && Pack_CastFind("spare:hand0") == 65,
               "no name finds a character of a pack that is off, and the others keep their numbers");
    packs[0].off = false;
    static Pack_Opened opened[] = {{PACK_LIST_CHARACTERS, "hand1"}};
    static const Pack_Unlock steps[] = {{.id = "first", .count = 1, .opens = opened, .open_count = 1}};
    packs[1].unlocks = steps;
    packs[1].unlock_count = 1;
    Test_Check(Pack_CastOpen(0) && Pack_CastOpen(1) && Pack_CastOpen(2) && !Pack_CastOpen(3), "Unlock All opens the whole row");
    packs[1].earned_only[PACK_LIST_CHARACTERS] = true;
    Test_Check(Pack_CastOpen(0) && Pack_CastOpen(1) && !Pack_CastOpen(2), "a step closes its character alone");
    scouts[0].hidden = true;
    Test_Check(!Pack_CastOpen(0), "a hidden character is not open");
    scouts[0].hidden = false;
    Pack_CastHide(66, "broken");
    Pack_CastHide(67, "broken");
    Test_Check(hides == 1, "a number that names nobody hides nobody");
    packs[1].character_count = MANY;
    Test_Check(Pack_CastCount() == MANY + 1 && Pack_CastByNumber(364) == &many[299] && !Pack_CastByNumber(365) &&
                   Pack_CastFind("spare:hand299") == 364,
               "the row runs past one byte");
    return 0;
}
