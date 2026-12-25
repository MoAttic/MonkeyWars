/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The boss fights of the trials: which opponent kind each boss level seats, and the state changes of the Bastille
 * shield and of the Tal Set lives in the round counters.
 */
#ifndef COMMON_BOSS_STATE_H
#define COMMON_BOSS_STATE_H

#include "COMMON/RENDERCOUNTERS.H"
#include "TYPES.H"

/** Opponent kinds of the boss presets. */
enum { BOSS_KIND_BASTILLE = 12, BOSS_KIND_MANTID = 13, BOSS_KIND_SYMBIONT = 14, BOSS_KIND_TALSET = 15 };
/** A full Bastille shield, and the times Tal Set falls before the fight is over. */
enum { BOSS_SHIELD_FULL = 100, BOSS_TALSET_LIVES = 3 };

/**
 * @param level Arena id.
 * @return The opponent kind of the level's boss, or 0 for a level with none.
 */
int Boss_KindOfLevel(s32 level);

/**
 * A hit on the Bastille shield. A shield that breaks starts the stun of the difficulty.
 * @param counters Round counters.
 * @param team Team byte of the boss's record: 0 stuns for 75 ticks, 1 and 2 for 60, any other starts no stun.
 * @param damage Damage in 256ths.
 * @return True when this hit broke the shield.
 */
bool Boss_BastilleHit(CGameStatus *counters, int team, s32 damage);

/**
 * One tick of the Bastille stun.
 * @param counters Round counters.
 * @return True while the tick is stunned, so the boss takes no input.
 */
bool Boss_BastilleStunTick(CGameStatus *counters);

/**
 * Raises the shield again once the stun ran out on a living boss.
 * @param counters Round counters.
 * @param health Health of the boss.
 * @return True when the shield came back now.
 */
bool Boss_BastilleRestore(CGameStatus *counters, s32 health);

/**
 * Tal Set fell.
 * @param counters Round counters.
 * @return True while Tal Set rises again.
 */
bool Boss_TalsetFall(CGameStatus *counters);

#endif
