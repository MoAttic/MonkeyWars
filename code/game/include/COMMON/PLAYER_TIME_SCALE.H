#ifndef COMMON_PLAYER_TIME_SCALE_H
#define COMMON_PLAYER_TIME_SCALE_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"

/* The pace of one player. The frame timing writes the step of the world once a frame and nothing else changes it. A player,
 * the weapon a player holds and a shot in the air each take a step of their own, passed on as a parameter. */

#define PLAYER_FX_HASTE 0x80u    /* the random power that speeds its holder up */
#define PLAYER_FX_SLOWMO 0x2000u /* slowed until timeScaleCountdown runs out */

#define PLAYER_SLOWMO_TIME_SCALE 0.25f
#define PLAYER_HASTE_TIME_SCALE 1.33333337f
#define PLAYER_STUN_DECAY_RATE 0.042857144f /* what a stun loses in one unit of world time */

/** The factor of a player's own time: slow motion wins over haste, and haste over the pace a stun left. */
static inline f32 Player_TimeScale(const SharedPlayer *player) {
    if ((u32)player->fxFlags & PLAYER_FX_SLOWMO) {
        return PLAYER_SLOWMO_TIME_SCALE;
    }
    if ((u32)player->fxFlags & PLAYER_FX_HASTE) {
        return PLAYER_HASTE_TIME_SCALE;
    }
    return player->timeScale > 0.0f ? player->timeScale : 1.0f;
}

/** The step a player's body takes in one step of the world. */
static inline f32 Player_FrameStep(const SharedPlayer *player, f32 worldStep) {
    return worldStep * Player_TimeScale(player);
}

/** The step of what a player holds or has fired. Slow motion holds it back. Haste and stun leave it alone, as on the
 * cartridge. */
static inline f32 Player_WeaponFrameStep(const SharedPlayer *player, f32 worldStep) {
    return (u32)player->fxFlags & PLAYER_FX_SLOWMO ? worldStep * PLAYER_SLOWMO_TIME_SCALE : worldStep;
}

/** The pace a stun leaves after one step of the world. Zero means no stun. */
static inline f32 Player_DecayStun(f32 timeScale, f32 worldStep) {
    const f32 left = timeScale - worldStep * PLAYER_STUN_DECAY_RATE;
    return timeScale == 0.0f || left < 0.0f ? 0.0f : left;
}
#endif
