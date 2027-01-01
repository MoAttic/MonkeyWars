// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PORT_PAUSE_STATE_H
#define PORT_PAUSE_STATE_H
/**
 * @module The one pause of the game, a MoTechPause of motech/pause.h, owned by the game thread.
 *
 * Every reason and the session go through this module. It alone writes simFrozen, matchPaused and
 * rumbleHeld of g_gameSession, holds the gameplay sounds, stops the motors and mutes the music under the pause bay.
 *
 * The Options of a paused match play the menu music, as on the cartridge. The cartridge leaves them straight for the match and
 * asks for the saved track there. Here they lead back to the bay, so the track returns unheard and Resume fades it in.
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

/**
 * Says whether the player stopped the game: the pause bay, the console or a window without the focus. A hold of the
 * game's own rules is none, and in a match over a network nothing is.
 * @return True while the game stands.
 */
bool G_PauseStands(void);

/**
 * Silences the music of the menus or of the match while the installer of ROMs is open, and fades it back in where it is.
 * @param held Whether it is silent. A song that starts meanwhile is not heard either.
 */
void G_PauseMusicHold(bool held);

/** Gives the music back at once for a confirmed quit, while the pause bay still stands. */
void G_PauseMusicLeave(void);

/** Plays the menu music over the Options in place of the song of the paused match. A second call changes nothing. */
void G_PauseMusicOptions(void);

/** Fades the menu music out on the way from the Options to the pause bay. */
void G_PauseMusicFade(void);

/**
 * Puts the song of the match back, from its start, in place of the menu music. The bay mutes it before its first note. A
 * pause that ends does the same and leaves it heard. A song the match itself asked for meanwhile is the one that comes back.
 */
void G_PauseMusicMatch(void);

#endif
