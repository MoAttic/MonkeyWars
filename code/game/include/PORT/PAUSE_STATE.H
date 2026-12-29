// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PORT_PAUSE_STATE_H
#define PORT_PAUSE_STATE_H
/**
 * @module The one pause of the game, a MoTechPause of motech/pause.h, owned by the game thread.
 *
 * Every reason and the session go through this module. It alone writes simFrozen, matchPaused and
 * rumbleHeld of g_gameSession, holds the gameplay sounds, stops the motors and mutes the music under the pause bay.
 */
#include "motech/pause.h"

/** Starts a solo pause with no reason and no hold of the game's own, and releases whatever the last
 * one held. */
void G_PauseStateReset(void);

/**
 * Raises or clears one local reason and applies what follows from it.
 * @param reason The reason. MOTECH_PAUSE_MENU is the pause bay of the match.
 * @param active Whether the reason stands.
 */
void G_PauseReason(MoTechPauseReason reason, bool active);

/**
 * Says whether the match is this machine's alone or shared over a network, where no local reason
 * stops the world.
 * @param session The session.
 */
void G_PauseSession(MoTechPauseSession session);

/**
 * Stops or runs the match clock for the game's own rules: an in game dialog and the match start
 * notice. It is no pause of the player, so it holds no sound.
 * @param held Whether the clock is held.
 */
void G_PauseWorldHold(bool held);

/**
 * Says whether a menu page hides the world. A match left behind such a page still runs, so its effects and voice lines are
 * held. Music and menu cues play on, and neither the clock nor the motors change.
 * @param hidden Whether the world is hidden.
 */
void G_PauseWorldHidden(bool hidden);

/** Gives the music back at once for a confirmed quit, while the pause bay still stands. */
void G_PauseMusicLeave(void);

#endif
