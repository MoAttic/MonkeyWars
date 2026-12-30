/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bosses of the cartridge and the champions by name.
 */
#include "trials/trials_boss.h"

#include <stddef.h>
#include <string.h>

#include "assets/pack_cast.h"
#include "motech/status.h"

/** A boss of the cartridge. */
typedef struct CartridgeBoss {
    const char *id;
    int character, level;
} CartridgeBoss;

static const CartridgeBoss k_cartridge[] = {
    {"bastille", TRIALS_BASTILLE, 4},
    {"syra", TRIALS_SYRA, 9},
    {"symbiont", TRIALS_SYMBIONT, 22},
    {"tal-set", TRIALS_TAL_SET, 35},
};
enum { CARTRIDGE_BOSSES = sizeof k_cartridge / sizeof k_cartridge[0] };

/** The fighters by number. The two after the last one that counts up are the Raptor and the Mantid Mites. */
static const char *const k_champions[] = {"turok", "mantid-drone", "campaigner", "fireborn", "mantid-soldier", "adon",
                                          "lord-of-the-dead", "elite-guard", "guardian", "juggernaut", "oblivion-spawn",
                                          "raptor", "mantid-mites"};
enum { CHAMPIONS = sizeof k_champions / sizeof k_champions[0], CHAMPION_COUNTED = 11, CHAMPION_RAPTOR = 17 };

/**
 * Finds a boss of the cartridge.
 * @param id The name.
 * @return The boss, or nullptr for any other name.
 */
static const CartridgeBoss *find_cartridge(const char *id) {
    for (int i = 0; i < CARTRIDGE_BOSSES; i++) {
        if (strcmp(k_cartridge[i].id, id) == 0) {
            return &k_cartridge[i];
        }
    }
    return nullptr;
}

/**
 * Tells whether a name is one of a pack.
 * @param id The name.
 * @return True for "<pack>:<character>", whether a pack has it or not.
 */
bool TrialsBoss_IsPack(const char *id) {
    return strchr(id, ':') != nullptr;
}

/**
 * Finds a boss of the cartridge.
 * @param id The name.
 * @return Its character number, or -1 for any other name.
 */
int TrialsBoss_Character(const char *id) {
    const CartridgeBoss *boss = find_cartridge(id);
    return boss != nullptr ? boss->character : -1;
}

/**
 * Finds the arena a boss fights in.
 * @param id The name.
 * @return The level, or -1 for any other name.
 */
int TrialsBoss_Level(const char *id) {
    const CartridgeBoss *boss = find_cartridge(id);
    return boss != nullptr ? boss->level : -1;
}

/**
 * Finds a champion: a fighter as a mini-boss, "raptor" of the cartridge or "<pack>:<character>" of a pack. It has more health
 * than a bot, stays down once it falls and fights in the arena of its room.
 * @param id The name.
 * @return Its character number, or -1 for any other name, a fighter that did not load and a body for bosses alone.
 */
int TrialsBoss_Champion(const char *id) {
    if (TrialsBoss_IsPack(id)) {
        const int number = Pack_CastFind(id);
        const Pack_Character *character = number >= 0 ? Pack_CastByNumber(number) : nullptr;
        return character != nullptr && Pack_CharacterOffered(character) ? number : -1;
    }
    for (int i = 0; i < CHAMPIONS; i++) {
        if (strcmp(k_champions[i], id) == 0) {
            return i < CHAMPION_COUNTED ? i : i - CHAMPION_COUNTED + CHAMPION_RAPTOR;
        }
    }
    return -1;
}

/**
 * Names the champions, those of the cartridge first.
 * @param place The place, from 0.
 * @return The name, or nullptr past the last one. TrialsBoss_Champion tells whether it can fight.
 */
const char *TrialsBoss_ChampionAt(int place) {
    if (place < CHAMPIONS) {
        return place >= 0 ? k_champions[place] : nullptr;
    }
    return Pack_CastName(PACK_CHARACTER_FIRST + place - CHAMPIONS);
}

/**
 * Finds who a boss looks like.
 * @param id The name of a boss or of a champion.
 * @return The character number, or -1 for a name nobody has.
 */
int TrialsBoss_Body(const char *id) {
    const int champion = TrialsBoss_Champion(id);
    return champion >= 0 ? champion : TrialsBoss_Character(id);
}

/**
 * Names the bosses.
 * @param place The place, from 0.
 * @return The name, or nullptr past the last one.
 */
const char *TrialsBoss_At(int place) {
    return place >= 0 && place < CARTRIDGE_BOSSES ? k_cartridge[place].id : nullptr;
}

/**
 * Tells whether an arena belongs to a boss.
 * @param level The level.
 * @return True for the arena of a boss. No other room plays there.
 */
bool TrialsBoss_OwnsLevel(int level) {
    for (int i = 0; i < CARTRIDGE_BOSSES; i++) {
        if (k_cartridge[i].level == level) {
            return true;
        }
    }
    return false;
}
