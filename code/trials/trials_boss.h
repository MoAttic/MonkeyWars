/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bosses and champions a room of a Trial may name.
 *
 * "bastille", "syra", "symbiont" and "tal-set" are the bosses, those of the cartridge. A mini-boss is a champion, which is a
 * fighter by name.
 */
#ifndef TRIALS_BOSS_H
#define TRIALS_BOSS_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The character numbers of the bosses of the cartridge. */
enum { TRIALS_BASTILLE = 11, TRIALS_SYRA = 12, TRIALS_SYMBIONT = 13, TRIALS_TAL_SET = 14 };

/**
 * Tells whether a name is one of a pack.
 * @param id The name.
 * @return True for "<pack>:<character>", whether a pack has it or not.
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
 * @return The level, or -1 for any other name.
 */
int TrialsBoss_Level(const char *id);

/**
 * Finds who a boss looks like.
 * @param id The name of a boss or of a champion.
 * @return The character number, or -1 for a name nobody has.
 */
int TrialsBoss_Body(const char *id);

/**
 * Finds a champion: a fighter as a mini-boss, "raptor" of the cartridge or "<pack>:<character>" of a pack. It has more health
 * than a bot, stays down once it falls and fights in the arena of its room.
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
 * @return True for the arena of a boss. No other room plays there.
 */
bool TrialsBoss_OwnsLevel(int level);

/**
 * Names the bosses.
 * @param place The place, from 0.
 * @return The name, or nullptr past the last one.
 */
const char *TrialsBoss_At(int place);

#ifdef __cplusplus
}
#endif

#endif
