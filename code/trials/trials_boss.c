/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bosses of the cartridge by name, and the calls through the seam to those of the packs.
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

static TrialsBossSource s_source;
static bool s_fighting;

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
 * Sets the fights of the packs. Call it before Trials_AuthoredOpen, which refuses a map with a boss nobody plays.
 * @param source The source, which is copied, or nullptr for none.
 */
void TrialsBoss_SetSource(const TrialsBossSource *source) {
    s_source = source != nullptr ? *source : (TrialsBossSource){0};
}

/**
 * Tells whether a name is one of a pack.
 * @param id The name.
 * @return True for "<pack>:<boss>", whether a pack has it or not.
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
 * @return The level, or -1 for a boss that nobody has.
 */
int TrialsBoss_Level(const char *id) {
    if (TrialsBoss_IsPack(id)) {
        return s_source.level != nullptr ? s_source.level(s_source.user, id) : -1;
    }
    const CartridgeBoss *boss = find_cartridge(id);
    return boss != nullptr ? boss->level : -1;
}

/**
 * Tells whether a boss is a mini-boss. It may guard any room, and its arena stays open to rooms with no boss.
 * @param id The name.
 * @return True for a mini-boss of a pack. The bosses of the cartridge are those of its story.
 */
bool TrialsBoss_IsMini(const char *id) {
    return TrialsBoss_IsPack(id) && s_source.mini != nullptr && s_source.mini(s_source.user, id);
}

/**
 * Finds a champion: a fighter as a mini-boss, "raptor" of the cartridge or "<pack>:<character>" of a pack. It has more health
 * than a bot, stays down once it falls and fights in the arena of its room. A boss of a pack goes before a fighter of its
 * name.
 * @param id The name.
 * @return Its character number, or -1 for any other name, a fighter that did not load and a body for bosses alone.
 */
int TrialsBoss_Champion(const char *id) {
    if (TrialsBoss_IsPack(id)) {
        const int number = TrialsBoss_Level(id) < 0 ? Pack_CastFind(id) : -1;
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
    if (champion >= 0) {
        return champion;
    }
    if (TrialsBoss_IsPack(id)) {
        return s_source.body != nullptr ? s_source.body(s_source.user, id) : -1;
    }
    return TrialsBoss_Character(id);
}

/**
 * Names the bosses, those of the cartridge first.
 * @param place The place, from 0.
 * @return The name, which lives as long as the source, or nullptr past the last one.
 */
const char *TrialsBoss_At(int place) {
    if (place < CARTRIDGE_BOSSES) {
        return place >= 0 ? k_cartridge[place].id : nullptr;
    }
    return s_source.at != nullptr ? s_source.at(s_source.user, place - CARTRIDGE_BOSSES) : nullptr;
}

/**
 * Tells whether an arena belongs to a boss.
 * @param level The level.
 * @return True for the arena of a story boss, of the cartridge or of a pack. No other room plays there.
 */
bool TrialsBoss_OwnsLevel(int level) {
    const char *boss;
    for (int i = 0; (boss = TrialsBoss_At(i)) != nullptr; i++) {
        if (TrialsBoss_Level(boss) == level && !TrialsBoss_IsMini(boss)) {
            return true;
        }
    }
    return false;
}

/**
 * Prepares the fight of a pack boss.
 * @param fight The fight.
 * @return The status of the source, or MOTECH_ERR_NOT_FOUND with no source.
 */
int TrialsBoss_Begin(const TrialsBossFight *fight) {
    if (s_source.begin == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    s_fighting = true; /* a source that refuses may have seated something, so its end runs too */
    return s_source.begin(s_source.user, fight);
}

/** Ends the fight that TrialsBoss_Begin prepared. With none it does nothing. */
void TrialsBoss_End(void) {
    if (s_fighting && s_source.end != nullptr) {
        s_source.end(s_source.user);
    }
    s_fighting = false;
}
