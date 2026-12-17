#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ > 4
extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
#else
extern void Barrel_FillDamagePacket(void *packet, s32 damageSource, s32 damage, float radius, s32 damageFlags, s32 shield);
#endif
extern void Playerai_ApplyDamagePacket(void *attacker, void *damageState, void *packet);
extern float g_frameElapsedTime;
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)






void Playerai_UpdateDelayedDamage(void *player) {
    Slot damage;
    f32 remainingDelay;
    f32 previousDelay;

    previousDelay = ((PlayerWeaponDelayStateView *)(player))->delayedDamageTimer;
    if (previousDelay > 0.0f) {
        remainingDelay = previousDelay - g_frameElapsedTime;
        ((PlayerWeaponDelayStateView *)(player))->delayedDamageTimer = remainingDelay;
        if ((remainingDelay <= 0.0f) && !(g_gameSettings & 1)) {
            Barrel_FillDamagePacket(&damage,
#if __SIZEOF_POINTER__ > 4
                          GUEST_PTR(((PlayerWeaponDelayStateView *)(player))->damageSource, void *),
#else
                          ((PlayerWeaponDelayStateView *)(player))->damageSource,
#endif
                          ((PlayerWeaponDelayStateView *)(player))->delayedDamage + 6400,
                          25.599998f, 0x4000, 0);
            Playerai_ApplyDamagePacket(player, &((PlayerWeaponDelayStateView *)(player))->damageState, &damage);
        }
    }
}
