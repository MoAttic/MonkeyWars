#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "RENDER/S1.H"

/* Decreases a float field at offset 0x12C0 by the given amount, clamps it from below at a floor, and when it reaches the floor builds and dispatches an event. Adapted from Playerai_AddReactionReserve, with the add, the clamp direction, the constant, the third argument (a field plus 0x1900), and a duplicated clamp assignment (which keeps the constant reloaded rather than held in a register) changed. */

extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);






void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource) {
    Slot damage;
    f32 reserveValue;
    f32 clampedReserve;

    reserveValue = ((SharedPlayer *)actor)->reserve - amount;
    clampedReserve = g_playerReserveBounds_de[1];
    if (!(reserveValue <= clampedReserve)) {
        if (actor != 0) {
            clampedReserve = reserveValue;
        } else {
            clampedReserve = reserveValue;
        }
    }
    reserveValue = g_playerReserveBounds_de[1];
    ((SharedPlayer *)actor)->reserve = clampedReserve;
    if (clampedReserve <= reserveValue) {
        Barrel_FillDamagePacket(&damage, damageSource, ((LevelActor *)actor)->behavior.health + 6400, 25.599998f, 128, 0);
        Playerai_ApplyDamagePacket(actor, &((LevelActor *)actor)->behavior.flags, &damage);
    }
}

/** Adds the argument scaled by g_playerImpulseScale to the object's float at 0x11DC and sets bit 0x2000 in its word at 0x122C. */






void Player_AddImpulse(void *actorView, f32 amount) {
    ((SharedPlayer *)actorView)->timeScaleCountdown = ((SharedPlayer *)actorView)->timeScaleCountdown + amount * g_playerImpulseScale;
    ((SharedPlayer *)actorView)->fxFlags = ((SharedPlayer *)actorView)->fxFlags | 0x2000;
}
