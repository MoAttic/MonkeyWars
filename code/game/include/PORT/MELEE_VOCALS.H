/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_MELEE_VOCALS_H
#define PORT_MELEE_VOCALS_H
/**
 * @module When a warrior screeches at a melee attack, by the setting g_meleeBattleCries. It rules the screech cues of the
 * cartridge and the attack cue of a pack character with a melee weapon. The sounds of the swipe and of the hit are no part
 * of it. With COMBAT a screech is heard when the swing hits a warrior, whether the swing or the hit comes first, and now and
 * then as a melee attacker sights a foe.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/VECTOR3.H"

struct SharedPlayer;

/** The values of g_meleeBattleCries. */
enum { MELEE_CRIES_COMBAT = 0, MELEE_CRIES_ORIGINAL = 1, MELEE_CRIES_OFF = 2 };

/**
 * Asks about a cue of an animation before it plays.
 * @param cue Cue id.
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @param holder The player whose weapon plays it, null for any other object.
 * @param gain Linear gain.
 * @return True when the cue is a screech that is not to play now.
 */
bool MeleeVocals_TakesClip(uint32_t cue, CVector3 position, intptr_t owner, const struct SharedPlayer *holder, float gain);

/**
 * Asks about the attack cue of a pack character before it plays.
 * @param player The attacker.
 * @return True when the player attacks in melee and the cue is not to play now.
 */
bool MeleeVocals_TakesPackAttack(struct SharedPlayer *player);

/**
 * Tells whether a player calls a battle cry at the sight of a foe: with COMBAT, in melee, with a screech or a pack voice.
 * @param player The player.
 */
bool MeleeVocals_CriesAtSight(const struct SharedPlayer *player);

/**
 * Plays the battle cry of a melee attacker who sights a foe: the screech of its claw and the attack line of its pack character.
 * @param player A player for whom MeleeVocals_CriesAtSight holds.
 */
void MeleeVocals_Cry(struct SharedPlayer *player);

/** Tells that a player hit another warrior. It plays the screech that waits for this hit. */
void MeleeVocals_Hit(struct SharedPlayer *player);

/** Ages the screeches and hits that wait for each other. Call it once for each tick in which the match moves. */
void MeleeVocals_Step(float seconds);

/** Forgets every screech and hit. A round start does. */
void MeleeVocals_Reset(void);

#endif
