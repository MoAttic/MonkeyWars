/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Unlock All switches of the additive packs. They are read from the accepted packs on each call. */
#include "assets/pack_cheats.h"

#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

/** The cvar of a list, before a dot and the id of the pack. nullptr for a list with no switch. */
static const char *const SWITCH_NAMES[PACK_LIST_COUNT] = {
    [PACK_LIST_CHARACTERS] = "g_unlockAllCharacters",
    [PACK_LIST_WEAPONS] = "g_unlockAllWeapons",
};
enum { SWITCH_BYTES = 32 + PACK_ID_BYTES };

static MoTechCvarRegistry *switches;

/**
 * Writes the cvar name of a switch. A pack id may hold a minus, which no cvar name takes, and never a dot, so a dot stands
 * for it and two packs never share a name.
 * @param out Receives the name.
 * @param pack The id of the pack.
 * @param list A list with a switch.
 */
static void switch_name(char out[SWITCH_BYTES], const char *pack, Pack_List list)
{
    Com_Text(out, SWITCH_BYTES, "%s.%s", SWITCH_NAMES[list], pack);
    for (char *at = out; *at; ++at)
        if (*at == '-') *at = '.';
}

/**
 * Tells whether a list of any pack has a switch at all.
 * @param list The list.
 * @return True for the characters and the weapons.
 */
static bool has_switch(Pack_List list)
{
    return (unsigned)list < PACK_LIST_COUNT && SWITCH_NAMES[list];
}

/**
 * Tells whether a step of a pack opens an entry of a list, so that the entry is closed before it.
 * @param pack The pack.
 * @param list The list.
 * @return True for a list with such an entry.
 */
static bool has_steps(const Pack_Additive *pack, Pack_List list)
{
    for (size_t i = 0; i < pack->unlock_count; ++i)
        for (size_t k = 0; k < pack->unlocks[i].open_count; ++k)
            if (pack->unlocks[i].opens[k].list == list) return true;
    return false;
}

/**
 * Tells whether a pack shows a list on the Cheats page: it has entries and the pack lets the player open them.
 * @param pack The pack.
 * @param list The list.
 * @return True for a list with a row.
 */
static bool has_row(const Pack_Additive *pack, Pack_List list)
{
    if (!has_switch(list) || pack->earned_only[list]) return false;
    return (list == PACK_LIST_CHARACTERS ? pack->character_count : pack->weapon_count) != 0;
}

/**
 * Finds the cvar of a switch.
 * @param pack The id of the pack.
 * @param list The list.
 * @return The cvar, nullptr when none is bound.
 */
static const MoTechCvar *switch_cvar(const char *pack, Pack_List list)
{
    char name[SWITCH_BYTES];
    if (!switches || !has_switch(list)) return nullptr;
    switch_name(name, pack, list);
    return motech_cvar_find(switches, name);
}

/**
 * Reads what the Cheats page shows for a list of a pack.
 * @param pack The pack.
 * @param list The list.
 * @return The switch.
 */
static Pack_Switch switch_of(const Pack_Additive *pack, Pack_List list)
{
    if (!has_row(pack, list)) return PACK_SWITCH_NONE;
    if (!has_steps(pack, list)) return PACK_SWITCH_OPEN;
    const MoTechCvar *cvar = switch_cvar(pack->id, list);
    if (!cvar) return PACK_SWITCH_NONE;
    return cvar->integer ? PACK_SWITCH_ON : PACK_SWITCH_OFF;
}

/**
 * Answers Pack_EntryOpen as a Pack_UnlockAllFn. A list with no cvar has nothing to turn, so it is open.
 * @param user Unused.
 * @param pack The id of the pack.
 * @param list The list.
 * @param id Unused, a switch opens its whole list.
 * @return True while Unlock All is on.
 */
static bool is_on(void *user, const char *pack, Pack_List list, const char *id)
{
    (void)user;
    (void)id;
    const MoTechCvar *cvar = switch_cvar(pack, list);
    return !cvar || cvar->integer;
}

/**
 * Checks the text of a switch as a MoTechCvarValidateFn.
 * @param user Unused.
 * @param value The text.
 * @return True for 0 and 1.
 */
static bool is_switch(void *user, const char *value)
{
    (void)user;
    return !strcmp(value, "0") || !strcmp(value, "1");
}

/**
 * Registers one switch over the value that the saved settings may hold for it.
 * @param pack The id of the pack.
 * @param list The list.
 * @return MOTECH_OK or the refusal of the registry.
 */
static int register_switch(const char *pack, Pack_List list)
{
    char name[SWITCH_BYTES];
    switch_name(name, pack, list);
    if (!motech_cvar_register(switches, name, "1", MOTECH_CVAR_ARCHIVE)) return MOTECH_ERR_INVALID;
    int status = motech_cvar_set_validator(switches, name, is_switch, nullptr);
    if (status != MOTECH_ERR_INVALID) return status;
    (void)fprintf(stderr, "cvars: %s holds no 0 or 1 and is on again\n", name);
    status = motech_cvar_reset(switches, name);
    return status == MOTECH_OK ? motech_cvar_set_validator(switches, name, is_switch, nullptr) : status;
}

/**
 * Registers the switches and makes Pack_EntryOpen ask them.
 * @param cvars The registry, nullptr to let go of the last one.
 * @return MOTECH_OK, or the refusal of the registry.
 */
int Pack_CheatsBind(MoTechCvarRegistry *cvars)
{
    switches = cvars;
    Pack_UnlockSources(cvars ? is_on : nullptr, nullptr, nullptr);
    for (size_t p = 0; cvars && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        for (size_t l = 0; l < PACK_LIST_COUNT; ++l) {
            const Pack_List list = (Pack_List)l;
            if (!has_row(pack, list) || !has_steps(pack, list)) continue;
            const int status = register_switch(pack->id, list);
            if (status != MOTECH_OK) return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Tells whether a pack has a tab on the Cheats page.
 * @param pack The pack.
 * @return True for a pack with a row that is on.
 */
static bool has_tab(const Pack_Additive *pack)
{
    const bool rows = has_row(pack, PACK_LIST_CHARACTERS) || has_row(pack, PACK_LIST_WEAPONS);
    return rows && !pack->off;
}

/**
 * Finds a pack by its place among those with a tab.
 * @param mod The place.
 * @return The pack, nullptr outside them.
 */
static const Pack_Additive *pack_at(int mod)
{
    for (size_t p = 0; mod >= 0 && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (has_tab(pack) && mod-- == 0) return pack;
    }
    return nullptr;
}

/**
 * Counts the packs that have a tab on the Cheats page.
 * @return The count.
 */
int Pack_CheatsCount(void)
{
    int count = 0;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) count += has_tab(Pack_AdditiveAt(p));
    return count;
}

/**
 * Gives the title of a pack that has a tab.
 * @param mod Its place.
 * @return The title, nullptr outside the count.
 */
const char *Pack_CheatsTitle(int mod)
{
    const Pack_Additive *pack = pack_at(mod);
    return pack ? pack->title : nullptr;
}

/**
 * Reads the switch of one list of a pack.
 * @param mod Its place.
 * @param list The list.
 * @return The switch, PACK_SWITCH_NONE outside the count.
 */
Pack_Switch Pack_CheatsState(int mod, Pack_List list)
{
    const Pack_Additive *pack = pack_at(mod);
    return pack ? switch_of(pack, list) : PACK_SWITCH_NONE;
}

/**
 * Turns the switch of one list of a pack.
 * @param mod Its place.
 * @param list The list.
 * @param on True to open every entry.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED for a list with nothing to turn, or the refusal of the registry.
 */
int Pack_CheatsSet(int mod, Pack_List list, bool on)
{
    const Pack_Additive *pack = pack_at(mod);
    const Pack_Switch now = pack ? switch_of(pack, list) : PACK_SWITCH_NONE;
    if (now != PACK_SWITCH_ON && now != PACK_SWITCH_OFF) return MOTECH_ERR_UNSUPPORTED;
    char name[SWITCH_BYTES];
    switch_name(name, pack->id, list);
    return motech_cvar_set(switches, name, on ? "1" : "0");
}
