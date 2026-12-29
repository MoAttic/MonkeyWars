/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Finds a bot that follows a route without getting anywhere and moves it on. */
#ifndef AI_NAV_STALL_H
#define AI_NAV_STALL_H
#include "COMMON/SHAREDCALLBACK5.H"

/**
 * Clears the progress watch, for a player that starts fresh.
 *
 * @param controller The bot, written.
 */
void Nav_ResetStall(AiController *controller);

/**
 * Steers a bot that is stepping away from the place it stalled at. The route waits while it does.
 *
 * @param controller The bot, read and written.
 * @return 1 while the bot steps away, 0 when its route is to steer it.
 */
s32 Nav_SteerStallEscape(AiController *controller);

/**
 * Gives a bot that stands on another floor than its point the nearest point it can walk to, and drops its route.
 *
 * @param controller The bot, read and written.
 */
void Nav_RejoinGraph(AiController *controller);

/**
 * Counts one routed think frame of a bot against the ground it has covered. A bot that stays in one place drops its route
 * and steps away, and it does not jump again until it has moved.
 *
 * @param controller The bot, read and written.
 */
void Nav_WatchRouteProgress(AiController *controller);

/**
 * Raises the search cost of the link a bot stalled on, so its next route goes round it where another way leads there.
 *
 * @param controller The bot, read.
 */
void Nav_AddStalledLinkCost(const AiController *controller);
#endif
