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

void TrialsBoss_SetSource(const TrialsBossSource *source) {
    s_source = source != nullptr ? *source : (TrialsBossSource){0};
}

bool TrialsBoss_IsPack(const char *id) {
    return strchr(id, ':') != nullptr;
}

int TrialsBoss_Character(const char *id) {
    const CartridgeBoss *boss = find_cartridge(id);
    return boss != nullptr ? boss->character : -1;
}

int TrialsBoss_Level(const char *id) {
    if (TrialsBoss_IsPack(id)) {
        return s_source.level != nullptr ? s_source.level(s_source.user, id) : -1;
    }
    const CartridgeBoss *boss = find_cartridge(id);
    return boss != nullptr ? boss->level : -1;
}

bool TrialsBoss_IsMini(const char *id) {
    return TrialsBoss_IsPack(id) && s_source.mini != nullptr && s_source.mini(s_source.user, id);
}

int TrialsBoss_Champion(const char *id) {
    if (TrialsBoss_IsPack(id)) {
        const int number = TrialsBoss_Level(id) < 0 ? Pack_CastFind(id) : -1;
        const Pack_Character *character = number >= 0 ? Pack_CastByNumber(number) : nullptr;
        return character != nullptr && !character->hidden ? number : -1;
    }
    for (int i = 0; i < CHAMPIONS; i++) {
        if (strcmp(k_champions[i], id) == 0) {
            return i < CHAMPION_COUNTED ? i : i - CHAMPION_COUNTED + CHAMPION_RAPTOR;
        }
    }
    return -1;
}

const char *TrialsBoss_ChampionAt(int place) {
    if (place < CHAMPIONS) {
        return place >= 0 ? k_champions[place] : nullptr;
    }
    return Pack_CastName(PACK_CHARACTER_FIRST + place - CHAMPIONS);
}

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

const char *TrialsBoss_At(int place) {
    if (place < CARTRIDGE_BOSSES) {
        return place >= 0 ? k_cartridge[place].id : nullptr;
    }
    return s_source.at != nullptr ? s_source.at(s_source.user, place - CARTRIDGE_BOSSES) : nullptr;
}

bool TrialsBoss_OwnsLevel(int level) {
    const char *boss;
    for (int i = 0; (boss = TrialsBoss_At(i)) != nullptr; i++) {
        if (TrialsBoss_Level(boss) == level && !TrialsBoss_IsMini(boss)) {
            return true;
        }
    }
    return false;
}

int TrialsBoss_Begin(const TrialsBossFight *fight) {
    if (s_source.begin == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    s_fighting = true; /* a source that refuses may have seated something, so its end runs too */
    return s_source.begin(s_source.user, fight);
}

void TrialsBoss_End(void) {
    if (s_fighting && s_source.end != nullptr) {
        s_source.end(s_source.user);
    }
    s_fighting = false;
}
