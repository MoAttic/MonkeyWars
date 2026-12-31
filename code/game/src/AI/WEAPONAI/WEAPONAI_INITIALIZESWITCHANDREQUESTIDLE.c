#include "COMMON/GAME_SESSION.H"
#include "PORT/MATCH_ROLES.H"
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
#include "WEAPONAI_SWITCH.H"

void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *weaponFireState) {
    LevelActor *weapon = actor;
    SharedPlayer *player = weapon->behavior.animation;

    Weapon_HoldPinned(player);
    Weaponai_SwitchToRequestedWeapon(weapon, player, weaponFireState);
    Actor_RequestActorState(actor, weaponFireState, 0);
}

void Weaponai_InitializeSwitchForSingleRound(struct LevelActor *actor, struct Dest *fireState) {
    SharedPlayer *player = actor->behavior.animation;

    Weapon_HoldPinned(player);
    Weaponai_SwitchToRequestedWeapon(actor, player, fireState);
    fireState->fireMode = 1;
    fireState->fireEnabled = 1;
}

#include "TYPES.H"
#include "WEAPONS/PLAYER_INVENTORY.H"

s32 Particle_CountOwnerListOneEffects(s32 *, void *);

/* Whether the grenade launcher's two fire modes lack rounds or are still charging. */
static bool Weaponai_LauncherBlocked(const SharedPlayer *player, const struct Dest *state) {
    if (state->fireMode == 2) {
        return state->chargeLevel > 0.0f || player->ammo[1] < 50;
    }
    return state->fireMode == 1 && player->ammo[1] < 10;
}

static bool Weaponai_WeaponBlocked(SharedPlayer *player, const struct Dest *state) {
    switch ((s16)(player->selectedWeapon - 1)) {
    case 10:
        return ((u32)player->inputFlags & 0x4000u) != 0;
    case 17:
        return player->icons != 2;
    case 8:
        return Weaponai_LauncherBlocked(player, state);
    case 11:
        return Particle_CountOwnerListOneEffects((s32 *)&g_world.batchSlotPool, player) >= 3;
    case 0:
        return state->fireEnabled == 0;
    default:
        return false;
    }
}

s32 Weaponai_CanStartFiring(void *owner, void *slot) {
    LevelActor *weaponOwner = (LevelActor *)owner;
    struct Dest *weaponSlot = slot;
    SharedPlayer *player = ((SharedPlayer *)(weaponOwner->behavior.animation));
    if (weaponSlot->chargeReserve > 0.0f || !Player_HasAmmoForMode(player, player->selectedWeapon)) {
        return 0;
    }
    const bool busy = player->jumpCooldown > 0.0f || player->locked != 0;
    if (G_IsMonkey(player->record) || busy) {
        return 0;
    }
    return !Weaponai_WeaponBlocked(player, weaponSlot);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
