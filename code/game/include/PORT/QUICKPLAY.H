#ifndef PORT_QUICKPLAY_H
#define PORT_QUICKPLAY_H
#include "TYPES.H"

extern long long n64c_boot_missing(const char *symbol);

/* A model's slot list names its weapons by model id: weapon n of the player's weapon flags is model id
 * WEAPON_MODEL_ID_BASE + n (the same base the results screens and the achievement code subtract). */
#define WEAPON_MODEL_ID_BASE 1219
#define WEAPON_COUNT 22 /* the length of Shared_PlayerSettingsRecord.weapons */

/* The match Quickplay builds seats four players, the humans first and bots in the rest. */
#define QUICKPLAY_PLAYERS 4
#define QUICKPLAY_DIFFICULTY_TIERS 3 /* bot difficulty tiers 0 to 2 */

/* The weapon flag index a model slot id names, or -1 when the id is not a weapon's. */
static inline s32 Weapon_IndexOfModelId(s32 id)
{
    return id >= WEAPON_MODEL_ID_BASE && id - WEAPON_MODEL_ID_BASE < WEAPON_COUNT ? id - WEAPON_MODEL_ID_BASE : -1;
}

/* Weapon flags 0 to 2 are the melee weapons: the war hammer, the raptor claw and the mite bite. */
#define WEAPON_LAST_MELEE_INDEX 2

/* Whether a model's eight weapon slots hold melee weapons alone: at least one weapon, and none past the melee flags. */
static inline int Weapon_SlotsAreMeleeOnly(const s32 *slots, int count)
{
    int weapons = 0, i;
    for (i = 0; i < count; ++i) {
        const s32 weapon = Weapon_IndexOfModelId(slots[i]);
        if (weapon < 0) continue;
        if (weapon > WEAPON_LAST_MELEE_INDEX) return 0;
        ++weapons;
    }
    return weapons > 0;
}

/* The human count of a Quickplay match, 1 to QUICKPLAY_PLAYERS. Anything else is a caller fault: the run stops with
 * its name. Returns 0 only from a run-on diagnostic boot, which records the stop and goes on. */
static inline int Quickplay_HumansOrStop(int humans)
{
    if (humans < 1 || humans > QUICKPLAY_PLAYERS) {
        n64c_boot_missing("quickplay human count outside 1 to 4");
        return 0;
    }
    return humans;
}

/* The bot count of a Quickplay match, 0 to QUICKPLAY_PLAYERS - 1 (one join request each), else a named stop (-1 from a
 * run-on diagnostic boot). */
static inline int Quickplay_BotsOrStop(int bots)
{
    if (bots < 0 || bots > QUICKPLAY_PLAYERS - 1) {
        n64c_boot_missing("quickplay bot count outside 0 to 3");
        return -1;
    }
    return bots;
}

/* The difficulty tier of a bot's join request, 0 to QUICKPLAY_DIFFICULTY_TIERS - 1, else a named stop (-1 from a
 * run-on diagnostic boot). */
static inline s32 Quickplay_TierOrStop(s32 tier)
{
    if (tier < 0 || tier >= QUICKPLAY_DIFFICULTY_TIERS) {
        n64c_boot_missing("quickplay bot difficulty tier outside 0 to 2");
        return -1;
    }
    return tier;
}

#endif
