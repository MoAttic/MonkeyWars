/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_DEATH_STAGE_H
#define PORT_DEATH_STAGE_H
/**
 * @module The death stage: g_deathStage 1 to 10 turns a match of bots into a showing of one death animation. The view of the
 * first camera stands still and sees up to three fighters from the side, in the order of their slots. They stand in a row on
 * flat ground, take no input, collect nothing and die in the same frame, once with the clip alone and once with the ragdoll it lets go into
 * (fighter/death_takes.h). Two lines name each take, and a third the frame in which the clip lets go. The match has no HUD.
 * The last picture stands until the match ends. The log names the start of each take and the end.
 */
#include <stdbool.h>

/** Answers whether the stage holds the match in play. */
bool G_DeathStageOn(void);

/**
 * Steps the stage by one built frame, before the players move.
 * @return True while it holds them, so nobody reads a pad or a bot.
 */
bool G_DeathStageStep(void);

#endif
