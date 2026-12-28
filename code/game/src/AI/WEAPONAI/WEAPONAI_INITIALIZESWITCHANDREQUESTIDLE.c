#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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
#include "PORT/RUNNER_MATCH.H"
#include "WEAPONS/WEAPON_RACK.H"

extern s32 g_gameLoopFrameCount;




void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *weaponFireState) {
    s16 index;
    u16 unsigned_index;
    void *owner;
    void *state;

    state = ((void *)(((LevelActor *)actor)->behavior.animation));
#line 28
    Weapon_HoldPinned(state);
    index = ((SharedPlayer *)state)->requestedWeapon;
    unsigned_index = (u16)((SharedPlayer *)state)->requestedWeapon;
    if ((((SharedPlayer *)state)->selectedWeapon != index) || (g_world.mode != 4)) {
        if (Weapon_IsPrimarySwitchGroup(index) != 0) {
            ((SharedPlayer *)state)->weaponChanged = 1;
        } else if (Weapon_IsSecondarySwitchGroup(index) != 0) {
            ((SharedPlayer *)state)->secondaryChanged = 1;
        } else if (Weapon_IsSpecialSwitchGroup(index) != 0) {
            ((SharedPlayer *)state)->specialChanged = 1;
        }
        ((SharedPlayer *)state)->selectedWeapon = (s16)unsigned_index;
        ((struct Dest *)weaponFireState)->table = Weapon_Info(state, (s16)unsigned_index)->states;
        ((struct Dest *)weaponFireState)->updateAngle = Weapon_Info(state, (s16)unsigned_index)->update;
        owner = ((void *)(((SharedPlayer *)state)->view));
#line 42
        if ((owner != 0) && ((u32)g_gameLoopFrameCount >= 5U)) {
            Camera_PostScreenMessage(g_gameSession.players, owner,
                ((void *)(*((void **)(Weapon_Info(((SharedPlayer *)state), ((SharedPlayer *)state)->selectedWeapon)->name)))));
        }
        ((struct Dest *)weaponFireState)->pitch = 0;
        ((struct Dest *)weaponFireState)->charge = 0;
        ((LevelActor *)actor)->team = 0;
        ((struct Dest *)weaponFireState)->chargeReserve = 0;
    }
    Actor_RequestActorState(actor, weaponFireState, 0);
}

void Weaponai_InitializeSwitchForSingleRound(struct LevelActor *actor, struct Dest *fireState) {
    s16 nextWeapon;
    u16 nextWeaponUnsigned;
    void *messageOwner;
    char *player;

    player = ((char *)(((LevelActor *)actor)->behavior.animation));
#line 61
    Weapon_HoldPinned(player);
    nextWeapon = ((SharedPlayer *)player)->requestedWeapon;
    nextWeaponUnsigned = (u16)((SharedPlayer *)player)->requestedWeapon;
    if ((((SharedPlayer *)player)->selectedWeapon != nextWeapon) || (g_world.mode != 4)) {
        if (Weapon_IsPrimarySwitchGroup(nextWeapon) != 0) {
            ((SharedPlayer *)player)->weaponChanged = 1;
        } else if (Weapon_IsSecondarySwitchGroup(nextWeapon) != 0) {
            ((SharedPlayer *)player)->secondaryChanged = 1;
        } else if (Weapon_IsSpecialSwitchGroup(nextWeapon) != 0) {
            ((SharedPlayer *)player)->specialChanged = 1;
        }
        ((SharedPlayer *)player)->selectedWeapon = (s16)nextWeaponUnsigned;
        fireState->table = Weapon_Info((SharedPlayer *)player, (s16)nextWeaponUnsigned)->states;
        fireState->updateAngle = Weapon_Info((SharedPlayer *)player, (s16)nextWeaponUnsigned)->update;
        messageOwner = ((void *)(((SharedPlayer *)player)->view));
#line 75
        if ((messageOwner != 0) && ((u32)g_gameLoopFrameCount >= 5U)) {
            Camera_PostScreenMessage(g_gameSession.players, messageOwner,
                          ((void *)(*((void **)(Weapon_Info(((SharedPlayer *)player), ((SharedPlayer *)player)->selectedWeapon)->name)))));
        }
        fireState->pitch = 0;
        fireState->charge = 0;
        ((LevelActor *)actor)->team = 0;
        fireState->chargeReserve = 0;
    }
    fireState->fireMode = 1;
    fireState->fireEnabled = 1;
}

#include "TYPES.H"
#include "WEAPONS/PLAYER_INVENTORY.H"

s32 Particle_CountOwnerListOneEffects(s32 *, void *);
s32 Weaponai_CanStartFiring(void *owner, void *slot) {
    LevelActor *weaponOwner = (LevelActor *)owner;
    struct Dest *weaponSlot = slot;
    SharedPlayer *player = ((SharedPlayer *)(weaponOwner->behavior.animation));
    if (weaponSlot->chargeReserve > 0.0f || !Player_HasAmmoForMode(player, player->selectedWeapon)) return 0;
    if ((((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled == 1 && g_gameSettings.counters.m_bFragTagOn != 0) || player->jumpCooldown > 0.0f || player->locked != 0) return 0;
#line 110
    switch ((s16)(player->selectedWeapon - 1)) {
    case 10:
        if ((u32)player->inputFlags & 0x4000u) return 0;
        break;
    case 17:
        if (player->icons != 2) return 0;
        break;
    case 8:
        if (weaponSlot->chargeLevel > 0.0f && weaponSlot->fireMode == 2) return 0;
        if (player->ammo[1] < 50 && weaponSlot->fireMode == 2) return 0;
        if (player->ammo[1] < 10) {
            if (weaponSlot->fireMode == 1) return 0;
        }
        break;
    case 11:
        if (Particle_CountOwnerListOneEffects(&g_world.batchSlotPool, player) >= 3) return 0;
        break;
    case 0:
        if (weaponSlot->fireEnabled == 0) return 0;
        break;
    default:
        break;
    }
    return 1;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
