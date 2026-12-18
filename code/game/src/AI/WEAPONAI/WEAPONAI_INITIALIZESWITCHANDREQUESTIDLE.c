#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "include_asm.h"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "TYPES.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/CHANNEL.H"
#include "PORT/NATIVE_HARNESS.H"

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
extern s32 g_gameLoopFrameCount;




void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *weaponFireState) {
    s16 index;
    u16 unsigned_index;
    void *owner;
    void *state;

#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(((Shared_ActorView *)actor)->self, void *);
#else
#line 27
    state = ((Shared_ActorView *)actor)->self;
#endif
#line 28
    Weapon_HoldPinned(state);
    index = ((Shared_ActorView *)state)->nextWeapon;
    unsigned_index = (u16)((Shared_ActorView *)state)->nextWeapon;
    if ((((Shared_ActorView *)state)->selectedAction != index) || (g_world.mode != 4)) {
        if (Weapon_IsPrimarySwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->weaponChanged = 1;
        } else if (Weapon_IsSecondarySwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->secondaryChanged = 1;
        } else if (Weapon_IsSpecialSwitchGroup(index) != 0) {
            ((Shared_ActorView *)state)->specialChanged = 1;
        }
        ((Shared_ActorView *)state)->selectedAction = unsigned_index;
#if __SIZEOF_POINTER__ > 4
        ((WeaponFireState *)weaponFireState)->animation = ((WeaponInfo *)GUEST_GET(g_weaponInfoByType[(s16)unsigned_index], void *))->animation;
#else
#line 39
        ((WeaponFireState *)weaponFireState)->animation = ((WeaponInfo *)g_weaponInfoByType[(s16)unsigned_index])->animation;
#endif
#if __SIZEOF_POINTER__ > 4
        ((WeaponFireState *)weaponFireState)->animationCount = ((WeaponInfo *)(GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction], void *)))->animationCount;
#else
#line 40
        ((WeaponFireState *)weaponFireState)->animationCount = ((WeaponInfo *)(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction]))->animationCount;
#endif
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(((Shared_ActorView *)state)->message, void *);
#else
#line 41
        owner = ((Shared_ActorView *)state)->message;
#endif
#line 42
        if ((owner != 0) && ((u32)g_gameLoopFrameCount >= 5U)) {
            Camera_PostScreenMessage(&g_frontendScreenStatus, owner,
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(*GUEST_GET(*GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction], N64cGuestPtr *), N64cGuestPtr *), void *));
#else
#line 44
                *(void **)*(void **)g_weaponInfoByType[((Shared_ActorView *)state)->selectedAction]);
#endif
        }
        ((WeaponFireState *)weaponFireState)->spinStep = 0;
        ((WeaponFireState *)weaponFireState)->spin = 0;
        ((Shared_Actor *)actor)->color = 0;
        ((WeaponFireState *)weaponFireState)->charge = 0;
    }
    Actor_RequestActorState(actor, weaponFireState, 0);
}

void Weaponai_InitializeSwitchForSingleRound(void *actor, WeaponFireState *fireState) {
    s16 nextWeapon;
    u16 nextWeaponUnsigned;
    void *messageOwner;
    char *player;

#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(((Shared_ActorView *)actor)->self, char *);
#else
#line 60
    player = ((Shared_ActorView *)actor)->self;
#endif
#line 61
    Weapon_HoldPinned(player);
    nextWeapon = ((Shared_ActorView *)player)->nextWeapon;
    nextWeaponUnsigned = (u16)((Shared_ActorView *)player)->nextWeapon;
    if ((((Shared_ActorView *)player)->selectedAction != nextWeapon) || (g_world.mode != 4)) {
        if (Weapon_IsPrimarySwitchGroup(nextWeapon) != 0) {
            ((Shared_ActorView *)player)->weaponChanged = 1;
        } else if (Weapon_IsSecondarySwitchGroup(nextWeapon) != 0) {
            ((Shared_ActorView *)player)->secondaryChanged = 1;
        } else if (Weapon_IsSpecialSwitchGroup(nextWeapon) != 0) {
            ((Shared_ActorView *)player)->specialChanged = 1;
        }
        ((Shared_ActorView *)player)->selectedAction = nextWeaponUnsigned;
#if __SIZEOF_POINTER__ > 4
        fireState->animation = ((WeaponInfo *)(GUEST_GET(g_weaponInfoByType[(s16)nextWeaponUnsigned], void *)))->animation;
#else
#line 72
        fireState->animation = ((WeaponInfo *)(g_weaponInfoByType[(s16)nextWeaponUnsigned]))->animation;
#endif
#if __SIZEOF_POINTER__ > 4
        fireState->animationCount = ((WeaponInfo *)(GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction], void *)))->animationCount;
#else
#line 73
        fireState->animationCount = ((WeaponInfo *)(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction]))->animationCount;
#endif
#if __SIZEOF_POINTER__ > 4
        messageOwner = GUEST_GET(((Shared_ActorView *)player)->message, void *);
#else
#line 74
        messageOwner = ((Shared_ActorView *)player)->message;
#endif
#line 75
        if ((messageOwner != 0) && ((u32)g_gameLoopFrameCount >= 5U)) {
            Camera_PostScreenMessage(&g_frontendScreenStatus, messageOwner,
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(*GUEST_GET(*GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction], N64cGuestPtr *), N64cGuestPtr *), void *));
#else
#line 77
                          **(void ***)g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction]);
#endif
        }
        fireState->spinStep = 0;
        fireState->spin = 0;
        ((Shared_Actor *)actor)->color = 0;
        fireState->charge = 0;
    }
    fireState->mode = 1;
    fireState->rounds = 1;
}
#endif

#include "TYPES.H"
#include "WEAPONS/PLAYER_INVENTORY.H"

#if __SIZEOF_POINTER__ > 4
typedef struct WeaponOwner { u8 pad0[0x1D8]; N64cGuestPtr player; } WeaponOwner;
#else
#line 92
typedef struct WeaponOwner { u8 pad0[0x1D8]; WeaponPlayer *player; } WeaponOwner;
#endif
typedef struct WeaponSlot {
    u8 pad0[0x130];
    f32 delay;
    u8 pad134[0x13C - 0x134];
    s32 mode13C;
    u8 pad140[0x144 - 0x140];
    s32 flag144;
    f32 timer148;
} WeaponSlot;
s32 Particle_CountOwnerListOneEffects(s32 *, void *);
extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, s32)
s32 Weaponai_CanStartFiring(void *owner, void *slot) {
    WeaponOwner *weaponOwner = (WeaponOwner *)owner;
    WeaponSlot *weaponSlot = (WeaponSlot *)slot;
#if __SIZEOF_POINTER__ > 4
    WeaponPlayer *player = GUEST_GET(weaponOwner->player, WeaponPlayer *);
#else
#line 107
    WeaponPlayer *player = weaponOwner->player;
#endif
    if (weaponSlot->delay > 0.0f || !Player_HasAmmoForMode(player, player->mode)) return 0;
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET(player->status, WeaponStatus *)->flag8F == 1 && g_gameSettings.counters.m_bFragTagOn != 0) || player->recoil > 0.0f || player->busy != 0) return 0;
#else
#line 109
    if ((player->status->flag8F == 1 && g_gameSettings.counters.m_bFragTagOn != 0) || player->recoil > 0.0f || player->busy != 0) return 0;
#endif
#line 110
    switch ((s16)(player->mode - 1)) {
    case 10:
        if (player->flags6AC & 0x4000) return 0;
        break;
    case 17:
        if (player->state788 != 2) return 0;
        break;
    case 8:
        if (weaponSlot->timer148 > 0.0f && weaponSlot->mode13C == 2) return 0;
        if (player->ammo < 50 && weaponSlot->mode13C == 2) return 0;
        if (player->ammo < 10) {
            if (weaponSlot->mode13C == 1) return 0;
        }
        break;
    case 11:
        if (Particle_CountOwnerListOneEffects(&g_actorParticleEffectSystem, player) >= 3) return 0;
        break;
    case 0:
        if (weaponSlot->flag144 == 0) return 0;
        break;
    }
    return 1;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_AI_WEAPONAI_WEAPONAI_INITIALIZESWITCHANDREQUESTIDLE_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_AI_WEAPONAI_WEAPONAI_INITIALIZESWITCHANDREQUESTIDLE_C.H"
#endif
#endif
/* end of guest layout checks */
