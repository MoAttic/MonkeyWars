/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PLAYER_EYE_H
#define PORT_PLAYER_EYE_H
/**
 * @module The eye of a player over the ground. The feet are set on every floor within reach in one step, so a stair or an
 * edge between two facets of an arena would throw the view up or down at once. The eye keeps its height instead and comes
 * after the feet on a spring with no overshoot. The camera, the aim and the weapon in the hand all read this one eye, and
 * the body that others see is drawn as far off its feet.
 */
#include <math.h>
#include <stdbool.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"

/** How fast the eye comes after the feet, in one unit of game time: two time constants fit in a fifteenth of a second. */
#define PLAYER_EYE_RATE 2.0f
/** The most the eye stands off its place over the feet. It is as far as the ground can take the feet in one step. */
#define PLAYER_EYE_REACH 51.2f

/** Puts the eye in its place over the feet at once, as at a spawn. */
static inline void Player_EyeReset(SharedPlayer *player)
{
    player->eyeLag = 0.0f;
    player->eyeSpeed = 0.0f;
}

/**
 * Steps the eye after the feet moved.
 *
 * @param player The player.
 * @param rise How far the move took the feet up.
 * @param stood True when the feet stood on the ground before the move. In the air the eye goes with them.
 * @param stands True when they stand on it after the move.
 * @param frameStep Length of the step in game time, above zero.
 */
static inline void Player_EyeStep(SharedPlayer *player, f32 rise, bool stood, bool stands, f32 frameStep)
{
    if (!stood || !stands) {
        player->eyeSpeed = 0.0f;
    } else if (fabsf(rise) > PLAYER_EYE_REACH) {
        Player_EyeReset(player); /* no walk goes so far, so the player was put there */
    } else {
        player->eyeLag -= rise;
    }
    const f32 kept = expf(-PLAYER_EYE_RATE * frameStep);
    const f32 pull = (player->eyeSpeed + PLAYER_EYE_RATE * player->eyeLag) * frameStep;
    player->eyeSpeed = (player->eyeSpeed - PLAYER_EYE_RATE * pull) * kept;
    player->eyeLag = fmaxf(-PLAYER_EYE_REACH, fminf(PLAYER_EYE_REACH, (player->eyeLag + pull) * kept));
}

/**
 * Gives the height of the eye over the feet.
 *
 * @param player The player.
 * @param swim How far the swim lowers the eye.
 * @return The height, never so low that the view goes into the ground.
 */
static inline f32 Player_EyeHeight(const SharedPlayer *player, f32 swim)
{
    return fmaxf(40.96f, player->weaponOffset.y + player->cameraHeightOffset - player->crouch - swim + player->eyeLag);
}

#endif
