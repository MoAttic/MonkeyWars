/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keeps the bots of a crowded match apart. A match of up to four fighters, the most the original game has, is no crowd: there
 * nothing here acts and no random number is drawn, so its bots move and fight as they always did. */
#ifndef AI_NAV_CROWD_H
#define AI_NAV_CROWD_H
#include "COMMON/SHAREDCALLBACK5.H"

/**
 * Tells whether a match has more fighters than the original game knows.
 *
 * @return True in a crowd.
 */
bool Nav_IsCrowd(void);

/**
 * Raises the search cost of the nodes that other fighters stand on, walk to or head for, so routes and pickup goals spread. The
 * search state is reset before it and the other costs are set.
 *
 * @param controller The bot that searches, read.
 */
void Nav_AddCrowdCosts(const AiController *controller);

/**
 * Gives how far a target counts for a bot. Each other bot that fights the target already makes it count as farther.
 *
 * @param controller The bot that chooses.
 * @param target The player it may fight.
 * @param distance How far the target is.
 * @return The distance to compare, the same one outside a crowd.
 */
f32 Nav_CrowdTargetDistance(const AiController *controller, const void *target, f32 distance);

/**
 * Tells whether a bot leaves a target to the bots that fight it already. It never leaves one that is close or that hit it last.
 *
 * @param controller The bot that chooses.
 * @param target The player it may fight.
 * @param distance How far the target is.
 * @return True for a target with enough opponents.
 */
bool Nav_CrowdTargetTaken(const AiController *controller, const void *target, f32 distance);

/**
 * Gives how much room a node has: the distance to the nearest fighter or to the nearest node another bot roams to.
 *
 * @param controller The bot that asks. It does not count.
 * @param node The node.
 * @return The distance, or infinity with nobody else in the match.
 */
f32 Nav_CrowdRoomAt(const AiController *controller, s32 node);

/**
 * Turns part of a bot's step away from the fighters beside it, and lets two that meet head on pass each other. It leaves alone a
 * bot that jumps, climbs, swims, rides or waits, its distance to the target it fights, and a step with no ground.
 *
 * @param controller The bot, after its behavior chose the step.
 */
void Nav_KeepApart(AiController *controller);

/**
 * Gives a bot that stepped aside the stick its behavior asked for, because a behavior that leaves the stick alone keeps the last one.
 *
 * @param controller The bot, before its behavior runs.
 */
void Nav_EndStepAside(AiController *controller);
#endif
