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

/** Tells whether a list has a switch at all. */
static bool has_switch(Pack_List list)
{
    return (unsigned)list < PACK_LIST_COUNT && SWITCH_NAMES[list];
}

/** Tells whether a step of the pack opens an entry of the list, so that the entry is closed before it. */
static bool has_steps(const Pack_Additive *pack, Pack_List list)
{
    for (size_t i = 0; i < pack->unlock_count; ++i)
        for (size_t k = 0; k < pack->unlocks[i].open_count; ++k)
            if (pack->unlocks[i].opens[k].list == list) return true;
    return false;
}

/** Finds the cvar of a switch, nullptr when none is bound. */
static const MoTechCvar *switch_cvar(const char *pack, Pack_List list)
{
    char name[SWITCH_BYTES];
    if (!switches || !has_switch(list)) return nullptr;
    switch_name(name, pack, list);
    return motech_cvar_find(switches, name);
}

/** What the Cheats page shows for a list of the pack. */
static Pack_Switch switch_of(const Pack_Additive *pack, Pack_List list)
{
    if (!has_switch(list) || pack->earned_only[list]) return PACK_SWITCH_NONE;
    if (!(list == PACK_LIST_CHARACTERS ? pack->character_count : pack->weapon_count)) return PACK_SWITCH_NONE;
    if (!has_steps(pack, list)) return PACK_SWITCH_OPEN;
    const MoTechCvar *cvar = switch_cvar(pack->id, list);
    if (!cvar) return PACK_SWITCH_NONE;
    return cvar->integer ? PACK_SWITCH_ON : PACK_SWITCH_OFF;
}

/** A Pack_UnlockAllFn. A list with no cvar has nothing to turn, so it is open. */
static bool is_on(void *user, const char *pack, Pack_List list, const char *id)
{
    (void)user;
    (void)id;
    const MoTechCvar *cvar = switch_cvar(pack, list);
    return !cvar || cvar->integer;
}

/** A MoTechCvarValidateFn: a switch is 0 or 1. */
static bool is_switch(void *user, const char *value)
{
    (void)user;
    return !strcmp(value, "0") || !strcmp(value, "1");
}

/** Registers one switch over the value that the saved settings may hold for it. */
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

int Pack_CheatsBind(MoTechCvarRegistry *cvars)
{
    switches = cvars;
    Pack_UnlockSources(cvars ? is_on : nullptr, nullptr, nullptr);
    for (size_t p = 0; cvars && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        for (size_t l = 0; l < PACK_LIST_COUNT; ++l) {
            const Pack_List list = (Pack_List)l;
            if (!has_switch(list) || pack->earned_only[list] || !has_steps(pack, list)) continue;
            const int status = register_switch(pack->id, list);
            if (status != MOTECH_OK) return status;
        }
    }
    return MOTECH_OK;
}

/** Tells whether a pack has a row on the Cheats page. */
static bool has_row(const Pack_Additive *pack)
{
    return switch_of(pack, PACK_LIST_CHARACTERS) != PACK_SWITCH_NONE || switch_of(pack, PACK_LIST_WEAPONS) != PACK_SWITCH_NONE;
}

/** Finds a pack by its place among those with a row, nullptr outside them. */
static const Pack_Additive *pack_at(int mod)
{
    for (size_t p = 0; mod >= 0 && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (has_row(pack) && mod-- == 0) return pack;
    }
    return nullptr;
}

int Pack_CheatsCount(void)
{
    int count = 0;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) count += has_row(Pack_AdditiveAt(p));
    return count;
}

const char *Pack_CheatsTitle(int mod)
{
    const Pack_Additive *pack = pack_at(mod);
    return pack ? pack->title : nullptr;
}

Pack_Switch Pack_CheatsState(int mod, Pack_List list)
{
    const Pack_Additive *pack = pack_at(mod);
    return pack ? switch_of(pack, list) : PACK_SWITCH_NONE;
}

int Pack_CheatsSet(int mod, Pack_List list, bool on)
{
    const Pack_Additive *pack = pack_at(mod);
    const Pack_Switch now = pack ? switch_of(pack, list) : PACK_SWITCH_NONE;
    if (now != PACK_SWITCH_ON && now != PACK_SWITCH_OFF) return MOTECH_ERR_UNSUPPORTED;
    char name[SWITCH_BYTES];
    switch_name(name, pack->id, list);
    return motech_cvar_set(switches, name, on ? "1" : "0");
}
