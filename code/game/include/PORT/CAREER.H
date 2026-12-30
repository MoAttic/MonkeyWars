/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The career counters of CAREER STATS. They stand in the local profile of a player beside the awards and never go to a
 * Controller Pak. They start at 0 with the first match this build counts.
 */
#ifndef PORT_CAREER_H
#define PORT_CAREER_H

#include <stdbool.h>

#include "motech/achievement.h"
#include "ui/screens/honors_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Adds a finished match to the counters: what the round counted for the seat, the match, a win and one match for its fighter.
 * @param all The profile of the player.
 * @param player The seat of a local player, from 0.
 * @param won The player won the match.
 * @return MOTECH_OK or the first refusal of the profile.
 */
int Career_AddMatch(MoTechAchievements *all, int player, bool won);

/**
 * Reads the counters and the most played fighter.
 * @param all The profile, or nullptr for a player with none, whose counters are 0.
 * @param out Receives them. With no match the fighter is Turok.
 */
void Career_Read(const MoTechAchievements *all, HonorsCareer *out);

#ifdef __cplusplus
}
#endif

#endif
