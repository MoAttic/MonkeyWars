#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "TYPES.H"
#include "COMMON/PLAYER_CALLS.H"
#include "AI/PLAYER/PLAYER_DRAWTINTEDPLAYER_DATA.H"

f32 Graphu64_ApproachValue(f32, f32, f32, f32);

void Playerai_UpdateReactionReserve(void *player, f32 frameStep) {
    if ((((struct SharedPlayer *) (void *)((s8 *) player))->health) != 0) {
        (((struct SharedPlayer *) (void *)((s8 *) player))->reserve) = Graphu64_ApproachValue((((struct SharedPlayer *) (void *)((s8 *) player))->reserve), g_playerReactionReserveTarget, g_playerReactionReserveApproachRate, frameStep);
    }
}

#include "COMMON/GAMEPLAY_REACTIONS.H"

void Playerai_AddReactionReserve(SharedPlayer *actor, f32 amount, void *source) {
    CDamageInfo packet;
    f32 value;
    f32 limited;
    value = actor->reserve + amount;
    limited = gReactionReserveMaximum;
    if (!(limited <= value)) {
        limited = value;
    }
    actor->reserve = limited;
    if (gReactionReserveMaximum <= limited) {
        Barrel_FillDamagePacket(&packet, source, 0x40000, 25.599998f, 128, 0);
        Playerai_ApplyDamagePacket((LevelActor *)actor, (struct Dest *)(void *)&actor->actor.behavior.flags, &packet);
    }
}
