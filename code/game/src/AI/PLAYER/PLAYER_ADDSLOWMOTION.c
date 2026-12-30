#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "RENDER/S1.H"
#include "RENDER/PLAYER_ADDSLOWMOTION.H"
#include "COMMON/PLAYER_CALLS.H"

/* Decreases a float field at offset 0x12C0 by the given amount, clamps it from below at a floor, and when it reaches the floor builds and dispatches an event. Adapted from Playerai_AddReactionReserve, with the add, the clamp direction, the constant, the third argument (a field plus 0x1900), and a duplicated clamp assignment (which keeps the constant reloaded rather than held in a register) changed. */







void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource) {
    CDamageInfo damage;
    f32 reserveValue;
    f32 clampedReserve;

    reserveValue = ((SharedPlayer *)actor)->reserve - amount;
    clampedReserve = g_playerReserveBounds_de[1];
    if (!(reserveValue <= clampedReserve)) {
        clampedReserve = reserveValue;
    }
    reserveValue = g_playerReserveBounds_de[1];
    ((SharedPlayer *)actor)->reserve = clampedReserve;
    if (clampedReserve <= reserveValue) {
        Barrel_FillDamagePacket(&damage, damageSource, ((LevelActor *)actor)->behavior.health + 6400, 25.599998f, 128, 0);
        Playerai_ApplyDamagePacket(actor, (struct Dest *)(void *)&((LevelActor *)actor)->behavior.flags, &damage);
    }
}

/** Slows a player down for a number of seconds more. */






void Player_AddSlowMotion(void *slowedPlayer, f32 seconds) {
    SharedPlayer *player = slowedPlayer;

    player->timeScaleCountdown = player->timeScaleCountdown + seconds * g_playerSlowMotionUnitsPerSecond;
    player->fxFlags = (u32)player->fxFlags | PLAYER_FX_SLOWMO;
}
