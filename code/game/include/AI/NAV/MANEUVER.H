/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steps every fighting bot shares: it looks for its target, dodges, and works its weapon. */
#ifndef AI_NAV_MANEUVER_H
#define AI_NAV_MANEUVER_H
#include "COMMON/SHAREDCALLBACK5.H"

/**
 * Gives the player a bot fights.
 *
 * @param brain The bot, with a target.
 * @return The player.
 */
SharedPlayer *Nav_CombatTarget(const AiController *brain);

/**
 * Looks for the target every fourth think frame and keeps what the bot saw in between.
 *
 * @param brain The bot, with a target.
 */
void Nav_PollTargetSight(AiController *brain);

/**
 * Sends a bot that climbs or swims to open ground when its target does neither.
 *
 * @param brain The bot.
 * @param target The player it fights.
 * @return 1 when the bot leaves the fight.
 */
s32 Nav_LeaveWaterOrWall(AiController *brain, const SharedPlayer *target);

/**
 * Dodges to the side of the bot's pattern, or stops the dodge where that side has no room.
 *
 * @param brain The bot.
 * @param speed The dodge, as a share of the full stick.
 */
void Nav_StrafeByPattern(AiController *brain, f32 speed);

/**
 * Tells whether a bot can walk toward an angle.
 *
 * @param brain The bot.
 * @param angle The angle in radians.
 * @return 1 with room to walk.
 */
s32 Nav_HasRoomToward(AiController *brain, f32 angle);

/**
 * Walks the route to a target the bot lost sight of.
 *
 * @param brain The bot.
 * @param node The node the target was last at.
 */
void Nav_FollowLostTarget(AiController *brain, s32 node);

/**
 * Takes note of the node a target moved to.
 *
 * @param brain The bot.
 * @param node The node the target is at.
 * @return 1 when it moved to a node no route leads to.
 */
s32 Nav_LostRouteToTarget(AiController *brain, s32 node);

/**
 * Runs one frame of a pursuit of a target in sight: the bot turns to it, dodges and works its weapon, and it backs off from
 * one that is too near.
 *
 * @param brain The bot.
 * @param target The player it chases.
 * @param retreat The combat step the bot keeps when it backs off.
 * @return 1 when the bot backs off.
 */
s32 Nav_PressPursuit(AiController *brain, SharedPlayer *target, s32 retreat);
#endif
