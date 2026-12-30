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
 * Gives how much room a node has: the distance to the nearest fighter or to the nearest node another bot roams to.
 *
 * @param controller The bot that asks. It does not count.
 * @param node The node.
 * @return The distance, or infinity with nobody else in the match.
 */
f32 Nav_CrowdRoomAt(const AiController *controller, s32 node);

/**
 * Turns part of a bot's step away from the fighters beside it, and lets two that meet head on pass each other. It leaves alone a
 * bot that jumps, climbs, swims, rides, waits or steps away from a stall, and its distance to the target it fights. A fighter
 * behind a wall does not count. A turned step that leads into a wall or off the ground goes along it instead, and
 * where that has no room either the step stays as it was.
 *
 * @param controller The bot, after its behavior chose the step.
 */
void Nav_KeepApart(AiController *controller);

/**
 * Gives the way over the ground that the stick of a player leads.
 *
 * @param player The player.
 * @return The angle in radians.
 */
f32 Nav_StepAngle(const SharedPlayer *player);

/**
 * Holds the stick of a bot toward a point for one frame, wherever it looks.
 *
 * @param controller The bot.
 * @param point The point.
 */
void Nav_StepToward(AiController *controller, const CVector3 *point);

/**
 * Gives a bot that stepped aside the stick its behavior asked for, because a behavior that leaves the stick alone keeps the last one.
 *
 * @param controller The bot, before its behavior runs.
 */
void Nav_EndStepAside(AiController *controller);
#endif
