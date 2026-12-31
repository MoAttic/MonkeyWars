/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the Unlock All switches of the packs (assets/pack_cheats.h) over the real cvars, the real unlock question and the
 * real character row. Only the accepted packs are faked: one that steps close in both lists, one that keeps its weapons to
 * its steps, one with no step, one that keeps its only list to its steps and one with arenas alone. */
#include "assets/pack_cheats.h"

#include <stdio.h>
#include <string.h>

#include "assets/pack_cast.h"
#include "motech/status.h"
#include "tests/test_check.h"

enum { BOTH, PART, FREE, SHOWN }; /* the packs with a row, in order */
enum { PACKS = 5, CLOSED_BOTH = 1, CLOSED_PART = 3 }; /* and the places of the closed characters in the row of all packs */

static const Pack_Character people[] = {{.id = "scout"}, {.id = "brute"}};
static const Pack_Weapon arms[] = {{.id = "bow"}, {.id = "club"}};
static const Pack_Arena yard[] = {{.id = "yard"}};
static Pack_Opened opened[] = {{PACK_LIST_CHARACTERS, "brute"}, {PACK_LIST_WEAPONS, "club"}, {PACK_LIST_ARENAS, "yard"}};
static const Pack_Unlock steps[] = {{.id = "first", .count = 1, .opens = opened, .open_count = 3}};

/* a-b and a_b differ in the one byte that no cvar name takes. */
static Pack_Additive packs[PACKS] = {
    {.id = "a-b", .title = "Both", .characters = people, .character_count = 2, .weapons = arms, .weapon_count = 2,
     .unlocks = steps, .unlock_count = 1},
    {.id = "a_b", .title = "Part", .characters = people, .character_count = 2, .weapons = arms, .weapon_count = 2,
     .unlocks = steps, .unlock_count = 1, .earned_only = {[PACK_LIST_WEAPONS] = true}},
    {.id = "earned", .title = "Earned", .weapons = arms, .weapon_count = 2, .unlocks = steps, .unlock_count = 1,
     .earned_only = {[PACK_LIST_WEAPONS] = true}},
    {.id = "free", .title = "Free", .characters = people, .character_count = 2},
    {.id = "ground", .title = "Ground", .arenas = yard, .arena_count = 1},
};
static size_t pack_count;

/**
 * Stands in for the catalog.
 * @return How many of the packs are accepted.
 */
size_t Pack_AdditiveCount(void)
{
    return pack_count;
}

/**
 * Stands in for the catalog.
 * @param index The place of a pack.
 * @return The pack, nullptr past the end.
 */
const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < pack_count ? &packs[index] : nullptr;
}

/**
 * Fails, since nothing here hides an entry.
 * @param pack Unused.
 * @param list Unused.
 * @param id Unused.
 * @param why Unused.
 */
void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why)
{
    (void)pack;
    (void)list;
    (void)id;
    (void)why;
    Test_Check(false, "a switch hides nothing");
}

/**
 * Asks for the weapon that the step opens.
 * @param pack The place of its pack in the catalog.
 * @return True while it may be chosen.
 */
static bool weapon_open(int pack)
{
    return Pack_EntryOpen(&packs[pack], PACK_LIST_WEAPONS, "club");
}

/** Lists the packs with a tab and the rows of each. */
static void check_categories(void)
{
    Test_Check(Pack_CheatsCount() == SHOWN, "each pack with something to unlock has a row, and no other");
    static const char *const titles[SHOWN] = {"Both", "Part", "Free"};
    for (int i = 0; i < SHOWN; ++i) Test_Check(!strcmp(Pack_CheatsTitle(i), titles[i]), titles[i]);
    Test_Check(!Pack_CheatsTitle(-1) && !Pack_CheatsTitle(SHOWN), "there is no row past them");
    Test_Check(Pack_CheatsState(BOTH, PACK_LIST_CHARACTERS) == PACK_SWITCH_ON &&
                   Pack_CheatsState(BOTH, PACK_LIST_WEAPONS) == PACK_SWITCH_ON,
               "both switches start on");
    Test_Check(Pack_CheatsState(BOTH, PACK_LIST_ARENAS) == PACK_SWITCH_NONE &&
                   Pack_CheatsState(BOTH, PACK_LIST_COUNT) == PACK_SWITCH_NONE &&
                   Pack_CheatsState(SHOWN, PACK_LIST_WEAPONS) == PACK_SWITCH_NONE,
               "no other list and no other pack has one");
    Test_Check(Pack_CheatsState(FREE, PACK_LIST_CHARACTERS) == PACK_SWITCH_OPEN &&
                   Pack_CheatsState(FREE, PACK_LIST_WEAPONS) == PACK_SWITCH_NONE,
               "a pack with no step is open and has no row for an empty list");
}

/**
 * Turns each switch alone.
 * @param cvars The registry of the switches.
 */
static void check_turns(const MoTechCvarRegistry *cvars)
{
    Test_Check(Pack_CastOpen(CLOSED_BOTH) && Pack_CastOpen(CLOSED_PART) && weapon_open(0), "everything is open at first");
    Test_Check(Pack_CheatsSet(BOTH, PACK_LIST_CHARACTERS, false) == MOTECH_OK, "the characters of a pack turn off");
    Test_Check(!Pack_CastOpen(CLOSED_BOTH) && Pack_CastOpen(CLOSED_BOTH - 1), "the one that a step opens is closed at once");
    Test_Check(weapon_open(0) && Pack_CheatsState(BOTH, PACK_LIST_WEAPONS) == PACK_SWITCH_ON, "the weapons stay as they are");
    Test_Check(Pack_CastOpen(CLOSED_PART) && Pack_CheatsState(PART, PACK_LIST_CHARACTERS) == PACK_SWITCH_ON,
               "so does the other pack");
    Test_Check(Pack_CheatsSet(BOTH, PACK_LIST_WEAPONS, false) == MOTECH_OK && !weapon_open(0), "the weapons turn off");
    Test_Check(Pack_CheatsSet(BOTH, PACK_LIST_CHARACTERS, true) == MOTECH_OK && Pack_CastOpen(CLOSED_BOTH) && !weapon_open(0),
               "the characters turn on again alone");
    Test_Check(Pack_EntryOpen(&packs[0], PACK_LIST_ARENAS, "yard"), "no switch closes an arena");
    const MoTechCvar *saved = motech_cvar_find(cvars, "g_unlockAllWeapons.a.b");
    Test_Check(saved && !saved->integer && (saved->flags & MOTECH_CVAR_ARCHIVE) != 0, "the choice is a saved setting");
}

/**
 * Turns what a pack does not allow or does not have.
 * @param cvars The registry of the switches.
 */
static void check_refusals(const MoTechCvarRegistry *cvars)
{
    Test_Check(Pack_CheatsState(PART, PACK_LIST_WEAPONS) == PACK_SWITCH_NONE &&
                   Pack_CheatsSet(PART, PACK_LIST_WEAPONS, true) == MOTECH_ERR_UNSUPPORTED && !weapon_open(1),
               "a pack that keeps its weapons to its steps has no switch for them, and they stay closed");
    Test_Check(!motech_cvar_find(cvars, "g_unlockAllWeapons.a_b") && motech_cvar_find(cvars, "g_unlockAllCharacters.a_b"),
               "and no setting that could open them");
    Test_Check(Pack_CheatsSet(FREE, PACK_LIST_CHARACTERS, false) == MOTECH_ERR_UNSUPPORTED && Pack_CastOpen(CLOSED_PART + 2),
               "a list that is open as a whole does not turn");
    Test_Check(Pack_CheatsSet(-1, PACK_LIST_CHARACTERS, false) == MOTECH_ERR_UNSUPPORTED &&
                   Pack_CheatsSet(SHOWN, PACK_LIST_CHARACTERS, false) == MOTECH_ERR_UNSUPPORTED &&
                   Pack_CheatsSet(BOTH, PACK_LIST_ARENAS, false) == MOTECH_ERR_UNSUPPORTED,
               "nor does one that is not there");
}

/**
 * Answers as the save of a player who did every step, or none.
 * @param user Whether they are done.
 * @param pack Unused.
 * @param step Unused.
 * @return True when they are.
 */
static bool saved_steps(void *user, const char *pack, const char *step)
{
    (void)pack;
    (void)step;
    return *(const bool *)user;
}

/**
 * Binds the save after the switches, as the start of the game does, then the switches again after the save. Neither takes the
 * place of the other.
 * @param cvars The registry of the switches.
 */
static void check_save(MoTechCvarRegistry *cvars)
{
    static bool done;
    Pack_UnlockProgress(saved_steps, &done);
    for (int round = 0; round < 2; ++round) {
        done = false;
        Test_Check(Pack_CheatsSet(BOTH, PACK_LIST_CHARACTERS, false) == MOTECH_OK && !Pack_CastOpen(CLOSED_BOTH),
                   "a switch that is off closes the character whose step is not done");
        Test_Check(!weapon_open(1), "and a list that its pack keeps to its steps is closed");
        done = true;
        Test_Check(Pack_CastOpen(CLOSED_BOTH) && weapon_open(1), "the saved step opens both");
        done = false;
        Test_Check(Pack_CheatsSet(BOTH, PACK_LIST_CHARACTERS, true) == MOTECH_OK && Pack_CastOpen(CLOSED_BOTH) && !weapon_open(1),
                   "Unlock All opens the character alone");
        Test_Check(Pack_CheatsBind(cvars) == MOTECH_OK, "the switches bind again");
    }
    Pack_UnlockProgress(nullptr, nullptr);
}

/**
 * Binds the switches with no pack, over saved settings and with no settings.
 * @return 0, a failed check exits.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Pack_CheatsBind(cvars) == MOTECH_OK && !Pack_CheatsCount() && !motech_cvar_count(cvars),
               "with no pack there is no row and no setting");
    pack_count = PACKS;
    /* The saved settings run before the packs mount: one holds a choice, one was edited by hand. */
    Test_Check(motech_cvar_register(cvars, "g_unlockAllCharacters.a_b", "0", MOTECH_CVAR_ARCHIVE) &&
                   motech_cvar_register(cvars, "g_unlockAllCharacters.a.b", "yes", MOTECH_CVAR_ARCHIVE),
               "the saved settings stand first");
    Test_Check(Pack_CheatsBind(cvars) == MOTECH_OK && motech_cvar_count(cvars) == 3, "a setting for each switch");
    Test_Check(Pack_CheatsState(PART, PACK_LIST_CHARACTERS) == PACK_SWITCH_OFF && !Pack_CastOpen(CLOSED_PART),
               "a saved choice holds");
    Test_Check(motech_cvar_set(cvars, "g_unlockAllCharacters.a_b", "2") == MOTECH_ERR_INVALID, "a switch takes 0 or 1 alone");
    Test_Check(Pack_CheatsSet(PART, PACK_LIST_CHARACTERS, true) == MOTECH_OK, "and turns back on");
    check_categories();
    check_turns(cvars);
    check_refusals(cvars);
    check_save(cvars);
    packs[0].off = true;
    Test_Check(Pack_CheatsCount() == SHOWN - 1 && !strcmp(Pack_CheatsTitle(0), "Part"), "a pack that is off has no tab");
    packs[0].off = false;
    Test_Check(Pack_CheatsBind(nullptr) == MOTECH_OK && weapon_open(0), "with no settings every switch is on");
    motech_cvar_registry_destroy(cvars);
    return 0;
}
