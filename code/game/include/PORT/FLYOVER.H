#ifndef PORT_FLYOVER_H
#define PORT_FLYOVER_H
/**
 * @module What the players do while the camera flies over an arena before its match. No one moves then. With g_flyoverRun 0
 * every player and bot stands idle. With 1 a held stick or the walk of a bot runs in place, the bug of the cartridge.
 */
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"

/**
 * Tells whether a camera flies: the track of a cartridge level or the camera tour of a pack arena.
 * @return True while it does.
 */
bool Player_FlyoverFlies(void);

/**
 * Tells whether the players must stand idle: a camera flies, or its track is asked for and starts with the next frame, and
 * g_flyoverRun is 0.
 * @return True while they must.
 */
bool Player_FlyoverHoldsIdle(void);

/**
 * Tells whether a player runs in place: a camera flies, g_flyoverRun is 1 and the player asks to move.
 * @param player The player.
 * @return True while the walk goes on without speed.
 */
bool Player_FlyoverRunsInPlace(const SharedPlayer *player);

#endif
