/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_LEVEL_PADS_H
#define PORT_LEVEL_PADS_H
/**
 * @module The teleporters and springs of the pack arena in play. On a cartridge level nothing here does anything.
 */
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"

/**
 * Lets the pads act on a living fighter after its step. A teleporter takes a fighter who enters its box, and not one who
 * arrives or starts in it, so two teleporters may lead onto each other. A spring throws a fighter who stands in its box.
 * @param player The fighter.
 * @param before Where the fighter stood before the step.
 */
void G_LevelPadsTouch(SharedPlayer *player, const CVector3 *before);

/**
 * Keeps the hands of a bot still while a spring carries it, since a push would take it past the landing.
 * @param controller The bot.
 * @return True while it flies, and the bot is steered.
 */
bool G_LevelPadsFlight(AiController *controller);

/**
 * Leads a bot whose next link starts at a pad onto that pad, and first off a teleporter that it stands in already.
 * @param controller The bot.
 * @param link The link it takes.
 * @return True when the bot is steered, false when the link is no pad link or is behind it.
 */
bool G_LevelPadsApproach(AiController *controller, const NavigationPortal *link);

#endif
