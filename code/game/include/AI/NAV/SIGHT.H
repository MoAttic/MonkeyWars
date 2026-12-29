/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a bot can see. Its sight ends where the view of its target ends, so it never sees or shoots a player from beyond what
 * that player's own picture shows. */
#ifndef AI_NAV_SIGHT_H
#define AI_NAV_SIGHT_H
#include "COMMON/SHAREDCALLBACK5.H"

/**
 * Gives how far a player can see: to the far plane of its view, or to where the fog in force hides everything before that.
 * A player with no view on this machine, a bot or a person on another one, sees as far as the region it stands in shows.
 *
 * @param player The player.
 * @return The distance, or infinity in a world without regions, which has no far plane to end sight.
 */
f32 Nav_SightLimit(const SharedPlayer *player);

/**
 * Tells whether a target is near enough for a bot to see it, walls apart.
 *
 * @param bot The bot.
 * @param target The player it looks at.
 * @return 1 within the sight limit of the target, 0 past it.
 */
s32 Nav_WithinSight(const SharedPlayer *bot, const SharedPlayer *target);

/**
 * Tells whether a player could see another one: it is within sight and no wall stands between their eyes. Where the player looks
 * does not count.
 *
 * @param viewer The player who looks.
 * @param target The player it looks for.
 * @return 1 when nothing hides the target.
 */
s32 Nav_CanSeePlayer(SharedPlayer *viewer, const SharedPlayer *target);

/**
 * Tells whether a bot sees a target: it is within sight and no wall stands between their eyes.
 *
 * @param brain The bot, or null.
 * @param target The player it looks at, or null.
 * @return 1 when it sees the target.
 */
s32 Nav_CanSeeTarget(const AiController *brain, const SharedPlayer *target);
#endif
