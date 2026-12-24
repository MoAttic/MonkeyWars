#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "TYPES.H"

extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);
extern float g_frameElapsedTime;






void Playerai_UpdateDelayedDamage(SharedPlayer *player) {
    DamagePacketWords damage;
    f32 remainingDelay;
    f32 previousDelay;

    previousDelay = player->pendingTime;
    if (previousDelay > 0.0f) {
        remainingDelay = previousDelay - g_frameElapsedTime;
        player->pendingTime = remainingDelay;
        if ((remainingDelay <= 0.0f) && !(g_gameSettings.flags & 1)) {
            Barrel_FillDamagePacket(&damage,
                          ((void *)(player->parent)),
                          player->actor.behavior.health + 6400,
                          25.599998f, 0x4000, 0);
            Playerai_ApplyDamagePacket(player, &player->actor.behavior, &damage);
        }
    }
}
