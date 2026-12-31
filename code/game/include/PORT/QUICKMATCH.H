#ifndef PORT_QUICKMATCH_H
#define PORT_QUICKMATCH_H
#include <stdio.h>
#include <stdlib.h>

#include "TYPES.H"
#include "qcommon/com_seat.h"

/**
 * Stops the run with the name of a caller fault.
 * @param message Name of the fault.
 */
[[noreturn]] static inline void Quickmatch_Stop(const char *message)
{
    (void)fprintf(stderr, "quickmatch: %s\n", message);
    abort();
}

/* A model's slot list names its weapons by model id: weapon n of the player's weapon flags is model id
 * WEAPON_MODEL_ID_BASE + n (the same base the results screens and the achievement code subtract). */
#define WEAPON_MODEL_ID_BASE 1219
#define WEAPON_COUNT 22 /* the length of Shared_PlayerSettingsRecord.weapons */

/* The local players a match seats, and the fighters the cartridge draws one for at least. */
#define QUICKMATCH_PLAYERS COM_SEAT_LOCAL_MAX
#define QUICKMATCH_DRAWN 4
#define QUICKMATCH_JOIN_REQUESTS COM_SEAT_MAX /* the bots the join requests seat */
#define QUICKMATCH_DIFFICULTY_TIERS 3 /* bot difficulty tiers 0 to 2 */

/* The weapon flag index a model slot id names, or -1 when the id is not a weapon's. */
static inline s32 Weapon_IndexOfModelId(s32 id)
{
    return id >= WEAPON_MODEL_ID_BASE && id - WEAPON_MODEL_ID_BASE < WEAPON_COUNT ? id - WEAPON_MODEL_ID_BASE : -1;
}

/* The melee weapons by their weapon flag. The Razor Wind and the Tek Crossbow stand between them, at 1 and 2. */
enum { WEAPON_MELEE_WARHAMMER = 0, WEAPON_MELEE_RAPTOR_CLAW = 16, WEAPON_MELEE_MITE_BITE = 17 };

/* The characters whose body is their weapon, and the answer for one who carries weapons. */
enum { CHARACTER_RAPTOR = 17, CHARACTER_MANTID_MITES = 18, WEAPON_NOT_BUILT_IN = -1 };

/**
 * Finds the weapon a character has by its body. The cartridge gives it by the number of the character when a round starts, whatever
 * the weapon slots of its definition name.
 * @param character Character number.
 * @return The weapon flag index, or WEAPON_NOT_BUILT_IN for a character who carries the weapons of its slots.
 */
static inline s32 Weapon_BuiltIn(s32 character)
{
    switch (character) {
    case CHARACTER_RAPTOR:
        return WEAPON_MELEE_RAPTOR_CLAW;
    case CHARACTER_MANTID_MITES:
        return WEAPON_MELEE_MITE_BITE;
    default:
        return WEAPON_NOT_BUILT_IN;
    }
}

/* Whether a weapon flag index is that of a melee weapon. */
static inline int Weapon_IsMelee(s32 weapon)
{
    return weapon == WEAPON_MELEE_WARHAMMER || weapon == WEAPON_MELEE_RAPTOR_CLAW || weapon == WEAPON_MELEE_MITE_BITE;
}

/* Whether a model's eight weapon slots hold melee weapons alone: at least one weapon, and no other kind. */
static inline int Weapon_SlotsAreMeleeOnly(const s32 *slots, int count)
{
    int weapons = 0, i;
    for (i = 0; i < count; ++i) {
        const s32 weapon = Weapon_IndexOfModelId(slots[i]);
        if (weapon < 0) continue;
        if (!Weapon_IsMelee(weapon)) return 0;
        ++weapons;
    }
    return weapons > 0;
}

/* The human count of a Quickmatch match, 0 to QUICKMATCH_PLAYERS, where 0 is a match of bots alone. Anything else is a
 * caller fault: the run stops with its name. */
static inline int Quickmatch_HumansOrStop(int humans)
{
    if (humans < 0 || humans > QUICKMATCH_PLAYERS) {
        Quickmatch_Stop("human count outside 0 to " COM_SEAT_LOCAL_MAX_TEXT);
    }
    return humans;
}

/* The bots of the join requests, 0 to QUICKMATCH_JOIN_REQUESTS, else a named stop. */
static inline int Quickmatch_BotsOrStop(int bots)
{
    if (bots < 0 || bots > QUICKMATCH_JOIN_REQUESTS) {
        Quickmatch_Stop("bot count outside 0 to " COM_SEAT_MAX_TEXT);
    }
    return bots;
}

/* The difficulty tier of a bot's join request, 0 to QUICKMATCH_DIFFICULTY_TIERS - 1, else a named stop. */
static inline s32 Quickmatch_TierOrStop(s32 tier)
{
    if (tier < 0 || tier >= QUICKMATCH_DIFFICULTY_TIERS) {
        Quickmatch_Stop("bot difficulty tier outside 0 to 2");
    }
    return tier;
}

#endif
