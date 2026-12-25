#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "TYPES.H"

extern float g_frameElapsedTime;






void Playerai_UpdateDelayedDamage(SharedPlayer *player) {
    CDamageInfo damage;
    f32 remainingDelay;
    f32 previousDelay;

    previousDelay = player->pendingTime;
    if (previousDelay > 0.0f) {
        remainingDelay = previousDelay - g_frameElapsedTime;
        player->pendingTime = remainingDelay;
        if ((remainingDelay <= 0.0f) && !((u32)g_gameSettings.flags & 1u)) {
            Barrel_FillDamagePacket(&damage,
                          ((void *)(player->parent)),
                          player->actor.behavior.health + 6400,
                          25.599998f, 0x4000, 0);
            Playerai_ApplyDamagePacket(player, &player->actor.behavior, &damage);
        }
    }
}
