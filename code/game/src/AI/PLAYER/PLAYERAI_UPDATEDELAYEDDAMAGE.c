#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "TYPES.H"

extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
extern void Playerai_ApplyDamagePacket(void *attacker, void *damageState, void *packet);
extern float g_frameElapsedTime;
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)






void Playerai_UpdateDelayedDamage(void *player) {
    DamagePacketWords damage;
    f32 remainingDelay;
    f32 previousDelay;

    previousDelay = ((PlayerWeaponDelayStateView *)(player))->delayedDamageTimer;
    if (previousDelay > 0.0f) {
        remainingDelay = previousDelay - g_frameElapsedTime;
        ((PlayerWeaponDelayStateView *)(player))->delayedDamageTimer = remainingDelay;
        if ((remainingDelay <= 0.0f) && !(g_gameSettings & 1)) {
            Barrel_FillDamagePacket(&damage,
                          ((void *)(((PlayerWeaponDelayStateView *)(player))->damageSource)),
                          ((PlayerWeaponDelayStateView *)(player))->delayedDamage + 6400,
                          25.599998f, 0x4000, 0);
            Playerai_ApplyDamagePacket(player, &((PlayerWeaponDelayStateView *)(player))->damageState, &damage);
        }
    }
}
