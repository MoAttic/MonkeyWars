/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_LEVEL_PADS_H
#define PORT_LEVEL_PADS_H
/**
 * @module The teleporters and springs of the pack arena in play. On a cartridge level nothing here does anything.
 */
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "assets/pack_arena.h"

/**
 * Lets the pads act on a living fighter after its step. A teleporter takes a fighter who enters its box, and not one who
 * arrives or starts in it, so two teleporters may lead onto each other. A spring throws a fighter who stands in its box, and
 * carries it on to the landing: no step of its own counts until it is down.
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
 * Tells which spring carries a fighter.
 * @param controller The controller of the fighter.
 * @return The spring, or null for a fighter on its own way.
 */
const Pack_Spring *G_LevelPadsCarrier(const AiController *controller);

/**
 * Leads a bot whose next link starts at a pad onto that pad, and first off a teleporter that it stands in already.
 * @param controller The bot.
 * @param link The link it takes.
 * @return True when the bot is steered, false when the link is no pad link or is behind it.
 */
bool G_LevelPadsApproach(AiController *controller, const NavigationPortal *link);

#endif
