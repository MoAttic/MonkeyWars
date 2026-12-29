/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bosses a room of a Trial may name, and the seam to the fights that packs bring.
 *
 * A boss has an open name: "bastille", "syra", "symbiont" and "tal-set" are those of the cartridge, "<pack>:<boss>" is one of a
 * pack. The maps and the run know a boss by its name and its arena alone. Whoever plays the fights of the packs sets a source.
 * A mini-boss is one that a pack ranks so, or a champion, which is a fighter by name.
 */
#ifndef TRIALS_BOSS_H
#define TRIALS_BOSS_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The character numbers of the bosses of the cartridge. */
enum { TRIALS_BASTILLE = 11, TRIALS_SYRA = 12, TRIALS_SYMBIONT = 13, TRIALS_TAL_SET = 14 };

/** What a boss fight starts with. */
typedef struct TrialsBossFight {
    const char *id; /* "<pack>:<boss>" */
    int tier;       /* a TrialsTier */
    int respawns;   /* the falls that lose the match */
    int seats;      /* the players of the side of the human, 1 or 2. They hold the first seats that are enabled */
} TrialsBossFight;

/**
 * The fights of the packs. Every function takes the user of the source.
 * @invariant An answer changes only when the packs are read again, so equal seeds give equal maps.
 */
typedef struct TrialsBossSource {
    /** Gives the name of a pack boss, "<pack>:<boss>" in the order of the names, or nullptr past the last one. */
    const char *(*at)(void *user, int place);
    /** Gives the level of the arena of a pack boss, or -1 for a boss no pack has. */
    int (*level)(void *user, const char *id);
    /** Tells whether a pack boss is a mini-boss, which shares its arena with rooms that have no boss. */
    bool (*mini)(void *user, const char *id);
    /** Gives the character number of the body of a pack boss, or -1 for a boss no pack has. */
    int (*body)(void *user, const char *id);
    /**
     * Prepares a fight. It runs at the launch, after the players are seated and before Stage_StartConfiguredMatch. It seats the
     * boss, and the room seats its bots after it.
     * @return MOTECH_OK, or the refusal that stops the launch, with its reason on stderr.
     */
    int (*begin)(void *user, const TrialsBossFight *fight);
    /** Ends the fight when its match is released, also after a refused launch. */
    void (*end)(void *user);
    void *user;
} TrialsBossSource;

/**
 * Sets the fights of the packs. Call it before Trials_AuthoredOpen, which refuses a map with a boss nobody plays.
 * @param source The source, which is copied, or nullptr for none.
 */
void TrialsBoss_SetSource(const TrialsBossSource *source);

/**
 * Tells whether a name is one of a pack.
 * @param id The name.
 * @return True for "<pack>:<boss>", whether a pack has it or not.
 */
bool TrialsBoss_IsPack(const char *id);

/**
 * Finds a boss of the cartridge.
 * @param id The name.
 * @return Its character number, or -1 for any other name.
 */
int TrialsBoss_Character(const char *id);

/**
 * Finds the arena a boss fights in.
 * @param id The name.
 * @return The level, or -1 for a boss that nobody has.
 */
int TrialsBoss_Level(const char *id);

/**
 * Tells whether a boss is a mini-boss. It may guard any room, and its arena stays open to rooms with no boss.
 * @param id The name.
 * @return True for a mini-boss of a pack. The bosses of the cartridge are those of its story.
 */
bool TrialsBoss_IsMini(const char *id);

/**
 * Finds who a boss looks like.
 * @param id The name of a boss or of a champion.
 * @return The character number, or -1 for a name nobody has.
 */
int TrialsBoss_Body(const char *id);

/**
 * Finds a champion: a fighter as a mini-boss, "raptor" of the cartridge or "<pack>:<character>" of a pack. It has more health
 * than a bot, stays down once it falls and fights in the arena of its room. A boss of a pack goes before a fighter of its name.
 * @param id The name.
 * @return Its character number, or -1 for any other name, a fighter that did not load and a body for bosses alone.
 */
int TrialsBoss_Champion(const char *id);

/**
 * Names the champions, those of the cartridge first.
 * @param place The place, from 0.
 * @return The name, or nullptr past the last one. TrialsBoss_Champion tells whether it can fight.
 */
const char *TrialsBoss_ChampionAt(int place);

/**
 * Tells whether an arena belongs to a boss.
 * @param level The level.
 * @return True for the arena of a story boss, of the cartridge or of a pack. No other room plays there.
 */
bool TrialsBoss_OwnsLevel(int level);

/**
 * Names the bosses, those of the cartridge first.
 * @param place The place, from 0.
 * @return The name, which lives as long as the source, or nullptr past the last one.
 */
const char *TrialsBoss_At(int place);

/**
 * Prepares the fight of a pack boss.
 * @param fight The fight.
 * @return The status of the source, or MOTECH_ERR_NOT_FOUND with no source.
 */
int TrialsBoss_Begin(const TrialsBossFight *fight);

/** Ends the fight that TrialsBoss_Begin prepared. With none it does nothing. */
void TrialsBoss_End(void);

#ifdef __cplusplus
}
#endif

#endif
