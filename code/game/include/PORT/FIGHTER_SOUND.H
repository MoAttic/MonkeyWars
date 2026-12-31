/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_FIGHTER_SOUND_H
#define PORT_FIGHTER_SOUND_H
/**
 * @module The sounds that pack characters make as they move and fight: footstep, jump, land, attack, the lines at the
 * sight of an enemy, for people and bots by one rule, and that of a chosen character. The call sites of the game play the
 * others through FIGHTER_BODY.H.
 */
struct SharedPlayer;

/* Steps the sounds of every player. Call it once for each tick in which the match moves. */
void Fighter_SoundStep(void);
/* Forgets what every player did. A round start does. */
void Fighter_SoundReset(void);
/* Plays the select line of a pack character that a player chose, for everyone alike. */
void Fighter_PlaySelect(int number);

#endif
